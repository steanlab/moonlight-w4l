#pragma once
// Pure helpers of the Adaptive mode (no ESPHome types, so they can be unit tested on a PC).
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>
#include <cstdint>
#include <cstring>
#include <ctime>
#ifdef ESP_PLATFORM
#include <esp_attr.h>
#include <esp_system.h>
#endif

inline float w4l_smooth(float x) {
  x = x < 0.0f ? 0.0f : (x > 1.0f ? 1.0f : x);
  return x * x * (3.0f - 2.0f * x);
}

// Colour temperature that follows the sun: 2700 K at the horizon and below, up to 6000 K when the sun
// is 25 degrees or more above it. Before noon (03:00..11:59) the whole curve is shifted by morning_bias_k.
inline float w4l_adaptive_kelvin(float elevation_deg, int hour, float morning_bias_k) {
  float k = 2700.0f + 3300.0f * w4l_smooth(elevation_deg / 25.0f);
  if (hour >= 3 && hour < 12)
    k += morning_bias_k;
  return k < 2700.0f ? 2700.0f : (k > 6500.0f ? 6500.0f : k);
}

// Lamp level 0..1 from the ambient light: 1 at or below lux_full, 0 at or above lux_off.
inline float w4l_adaptive_level_lux(float lux, float lux_full, float lux_off) {
  if (lux_off <= lux_full)
    return lux <= lux_full ? 1.0f : 0.0f;
  return w4l_smooth((lux_off - lux) / (lux_off - lux_full));
}

// Same from the sun only (used when no light sensor reading is fresh): 0 above 10 degrees, 1 below -4.
inline float w4l_adaptive_level_sun(float elevation_deg) {
  return w4l_smooth((10.0f - elevation_deg) / 14.0f);
}

// Yeelight style flow text: "count,action,duration,mode,value,brightness,duration,mode,value,brightness,..."
// Returns the number of complete 4-number steps (0 = text rejected, nothing changed).
inline int w4l_parse_flow(const std::string &text, std::vector<int> &steps, int &count, int &action) {
  std::vector<int> v;
  std::string tok;
  for (size_t i = 0; i <= text.size(); i++) {
    const char c = i < text.size() ? text[i] : ',';
    if (c == ',') {
      if (!tok.empty())
        v.push_back(atoi(tok.c_str()));
      tok.clear();
    } else if (c != ' ') {
      tok += c;
    }
  }
  if (v.size() < 6)
    return 0;
  const size_t n = (v.size() - 2) / 4;
  count = v[0] < 0 ? 0 : v[0];
  action = (v[1] >= 0 && v[1] <= 2) ? v[1] : 0;
  steps.assign(v.begin() + 2, v.begin() + 2 + n * 4);
  return (int) n;
}

// ---- Circadian helpers (all times are minutes since midnight) ----
inline int w4l_min_to(int now_min, int target_min) { return ((target_min - now_min) % 1440 + 1440) % 1440; }

struct W4LCaps {
  float kelvin_max;
  float bri_max;
};

// Wind-down before sleep (expert consensus: evening light at the eye low and short-wavelength poor from 3 h before bed).
// From lead_min before bedtime the colour temperature cap slides from 6500 K down to 3000 K (reached halfway) and the
// brightness cap slides from 100 % down to final_bri at bedtime. From bedtime until wake_min it stays at 2700 K / final_bri.
inline W4LCaps w4l_winddown_caps(int now_min, int bed_min, int wake_min, int lead_min, float final_bri) {
  W4LCaps c = {6500.0f, 1.0f};
  const int to_bed = w4l_min_to(now_min, bed_min);
  if (lead_min > 0 && to_bed <= lead_min) {
    const float p = 1.0f - (float) to_bed / (float) lead_min;
    c.kelvin_max = 6500.0f - 3500.0f * w4l_smooth(p * 2.0f);
    c.bri_max = 1.0f - (1.0f - final_bri) * w4l_smooth(p);
  } else if ((1440 - to_bed) % 1440 < w4l_min_to(bed_min, wake_min)) {
    c.kelvin_max = 2700.0f;
    c.bri_max = final_bri;
  }
  return c;
}

// Daytime window: from the wake-up time to lead_min before bedtime.
inline bool w4l_in_daytime(int now_min, int wake_min, int bed_min, int lead_min) {
  const int len = w4l_min_to(wake_min, bed_min - lead_min);
  return w4l_min_to(wake_min, now_min) < len;
}

// ---- fault indication -------------------------------------------------------------------------------
struct W4LFaultIn {
  bool wifi_lost = false;
  bool crash = false;
  bool time_bad = false;
  bool flora_lost = false;
  bool leader_lost = false;
  bool hot = false;  // chip above the warning temperature: text only, no flashing
  std::string crash_txt;
};

// sev 2 = red (the lamp cannot be controlled or restarted after a fault), 1 = yellow (a function is missing).
// code = number of flashes (which fault of that colour).
struct W4LFault {
  int sev = 0;
  int code = 0;
  std::string text;
};

inline W4LFault w4l_fault_eval(const W4LFaultIn &in) {
  W4LFault o;
  auto add = [&](int s, int c, const std::string &t) {
    if (!o.text.empty())
      o.text += "; ";
    o.text += t;
    if (s > o.sev) {
      o.sev = s;
      o.code = c;
    }
  };
  if (in.wifi_lost)
    add(2, 1, "No WiFi");
  if (in.crash)
    add(2, 3, "Restarted after a fault: " + in.crash_txt);
  if (in.time_bad)
    add(1, 1, "Time not synced");
  if (in.flora_lost)
    add(1, 2, "Mi Flora silent");
  if (in.leader_lost)
    add(1, 3, "Partner lamp not heard");
  if (in.hot)
    add(0, 0, "Chip hot");
  if (o.text.empty())
    o.text = "OK";
  return o;
}

#ifdef ESP_PLATFORM
// why the chip restarted this time; fault = true for crashes, watchdogs and power dips
inline std::string w4l_reset_text(bool &fault) {
  fault = false;
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON: return "Power on";
    case ESP_RST_SW: return "Software restart";
    case ESP_RST_EXT: return "External reset";
    case ESP_RST_DEEPSLEEP: return "Deep sleep wake";
    case ESP_RST_PANIC: fault = true; return "Crash";
    case ESP_RST_INT_WDT: fault = true; return "Interrupt watchdog";
    case ESP_RST_TASK_WDT: fault = true; return "Task watchdog";
    case ESP_RST_WDT: fault = true; return "Watchdog";
    case ESP_RST_BROWNOUT: fault = true; return "Brownout (power dip)";
    default: return "Other";
  }
}
#endif

// ---- event log in RTC memory --------------------------------------------------------------------------
// The last events of the lamp, kept in RTC RAM: no flash writes at all. It survives a restart of the chip
// (crash, watchdog, OTA, software restart) and is empty after the power was cut.
struct W4LEventStore {
  uint32_t magic;
  uint16_t len;
  char buf[480];  // lines separated by '\n', oldest first
};
#ifdef ESP_PLATFORM
RTC_NOINIT_ATTR static W4LEventStore w4l_ev;
#else
static W4LEventStore w4l_ev;
#endif
static const uint32_t W4L_EV_MAGIC = 0x57344C31;  // "W4L1"
static const int W4L_EV_MAX_LINES = 10;

inline void w4l_ev_init() {
  if (w4l_ev.magic != W4L_EV_MAGIC || w4l_ev.len >= sizeof(w4l_ev.buf) || w4l_ev.buf[w4l_ev.len] != '\0') {
    memset(&w4l_ev, 0, sizeof(w4l_ev));
    w4l_ev.magic = W4L_EV_MAGIC;
  }
}

inline int w4l_ev_lines() {
  int n = 0;
  for (int i = 0; i < (int) w4l_ev.len; i++)
    if (w4l_ev.buf[i] == '\n')
      n++;
  return n;
}

inline void w4l_ev_drop_oldest() {
  int cut = 0;
  while (cut < (int) w4l_ev.len && w4l_ev.buf[cut] != '\n')
    cut++;
  cut++;  // the newline too
  if (cut > (int) w4l_ev.len)
    cut = w4l_ev.len;
  memmove(w4l_ev.buf, w4l_ev.buf + cut, w4l_ev.len - cut);
  w4l_ev.len -= cut;
  w4l_ev.buf[w4l_ev.len] = '\0';
}

// one line: "<stamp> <text>", at most 60 characters
inline void w4l_ev_add(const std::string &stamp, const std::string &text) {
  w4l_ev_init();
  std::string line = stamp + " " + text;
  if (line.size() > 60)
    line.resize(60);
  for (auto &c : line)
    if (c == '\n' || c == '\r')
      c = ' ';
  const int need = (int) line.size() + 1;
  while (w4l_ev.len > 0 && (w4l_ev.len + need >= (int) sizeof(w4l_ev.buf) || w4l_ev_lines() >= W4L_EV_MAX_LINES))
    w4l_ev_drop_oldest();
  memcpy(w4l_ev.buf + w4l_ev.len, line.c_str(), line.size());
  w4l_ev.len += line.size();
  w4l_ev.buf[w4l_ev.len++] = '\n';
  w4l_ev.buf[w4l_ev.len] = '\0';
}

// newest first, lines joined by " | ", at most 255 characters (the limit of a state in Home Assistant)
inline std::string w4l_ev_text() {
  w4l_ev_init();
  std::vector<std::string> lines;
  std::string cur;
  for (int i = 0; i < (int) w4l_ev.len; i++) {
    if (w4l_ev.buf[i] == '\n') {
      lines.push_back(cur);
      cur.clear();
    } else {
      cur += w4l_ev.buf[i];
    }
  }
  std::string out;
  for (int i = (int) lines.size() - 1; i >= 0; i--) {
    const std::string add = (out.empty() ? "" : " | ") + lines[i];
    if (out.size() + add.size() > 255)
      break;
    out += add;
  }
  return out.empty() ? std::string("(empty)") : out;
}

// ---- manual colour control ----
// hue 0..360 degrees, saturation 0..1 <-> rgb 0..1 (full value). Own code, so it can be tested on a PC.
inline void w4l_hs_to_rgb(float hue, float sat, float &r, float &g, float &b) {
  hue = fmodf(hue, 360.0f);
  if (hue < 0.0f)
    hue += 360.0f;
  sat = std::min(1.0f, std::max(0.0f, sat));
  const float h = hue / 60.0f;
  const int i = ((int) h) % 6;
  const float f = h - floorf(h);
  const float p = 1.0f - sat, q = 1.0f - sat * f, t = 1.0f - sat * (1.0f - f);
  switch (i) {
    case 0: r = 1.0f; g = t; b = p; break;
    case 1: r = q; g = 1.0f; b = p; break;
    case 2: r = p; g = 1.0f; b = t; break;
    case 3: r = p; g = q; b = 1.0f; break;
    case 4: r = t; g = p; b = 1.0f; break;
    default: r = 1.0f; g = p; b = q; break;
  }
}

inline void w4l_rgb_to_hs(float r, float g, float b, float &hue, float &sat) {
  const float mx = std::max(r, std::max(g, b)), mn = std::min(r, std::min(g, b));
  const float d = mx - mn;
  sat = mx > 0.0001f ? d / mx : 0.0f;
  if (d < 0.0001f) {
    hue = 0.0f;
    return;
  }
  if (mx == r)
    hue = 60.0f * fmodf((g - b) / d, 6.0f);
  else if (mx == g)
    hue = 60.0f * ((b - r) / d + 2.0f);
  else
    hue = 60.0f * ((r - g) / d + 4.0f);
  if (hue < 0.0f)
    hue += 360.0f;
}

// colour presets of the "Colour preset" select (index 0 is "Custom", not a colour)
struct W4LPreset {
  const char *name;
  float hue;
  float sat;  // percent
};
static const W4LPreset w4l_presets[] = {
    {"Custom", 0, 0},     {"Red", 0, 100},     {"Orange", 28, 100}, {"Yellow", 55, 100}, {"Green", 120, 100},
    {"Cyan", 180, 100},   {"Blue", 240, 100},  {"Purple", 275, 100}, {"Pink", 335, 60},
};
static const int W4L_PRESET_COUNT = 9;

// which preset is the given colour (hue degrees, saturation percent)? 0 = none of them
inline int w4l_preset_index(float hue, float sat_pct) {
  for (int i = 1; i < W4L_PRESET_COUNT; i++) {
    float dh = fabsf(hue - w4l_presets[i].hue);
    if (dh > 180.0f)
      dh = 360.0f - dh;
    if (dh <= 6.0f && fabsf(sat_pct - w4l_presets[i].sat) <= 8.0f)
      return i;
  }
  return 0;
}

// ---- location (time zone and coordinates) ----
// order and names are the same as in the options of the "Location" select (after its first option "Firmware default")
struct W4LCity {
  const char *name;
  const char *tz;  // POSIX time zone string
  float lat;
  float lon;
};
static const W4LCity w4l_cities[] = {
    {"Warsaw", "CET-1CEST,M3.5.0,M10.5.0/3", 52.2297f, 21.0122f},
    {"Berlin", "CET-1CEST,M3.5.0,M10.5.0/3", 52.5200f, 13.4050f},
    {"Paris", "CET-1CEST,M3.5.0,M10.5.0/3", 48.8566f, 2.3522f},
    {"Rome", "CET-1CEST,M3.5.0,M10.5.0/3", 41.9028f, 12.4964f},
    {"Prague", "CET-1CEST,M3.5.0,M10.5.0/3", 50.0755f, 14.4378f},
    {"London", "GMT0BST,M3.5.0/1,M10.5.0", 51.5072f, -0.1276f},
    {"Lisbon", "WET0WEST,M3.5.0/1,M10.5.0", 38.7223f, -9.1393f},
    {"Kyiv", "EET-2EEST,M3.5.0/3,M10.5.0/4", 50.4501f, 30.5234f},
    {"Vilnius", "EET-2EEST,M3.5.0/3,M10.5.0/4", 54.6872f, 25.2797f},
    {"Riga", "EET-2EEST,M3.5.0/3,M10.5.0/4", 56.9496f, 24.1052f},
    {"Tallinn", "EET-2EEST,M3.5.0/3,M10.5.0/4", 59.4370f, 24.7536f},
    {"Helsinki", "EET-2EEST,M3.5.0/3,M10.5.0/4", 60.1699f, 24.9384f},
    {"Minsk", "<+03>-3", 53.9006f, 27.5590f},
    {"Moscow", "MSK-3", 55.7558f, 37.6173f},
    {"Istanbul", "<+03>-3", 41.0082f, 28.9784f},
    {"Tbilisi", "<+04>-4", 41.7151f, 44.8271f},
    {"New York", "EST5EDT,M3.2.0,M11.1.0", 40.7128f, -74.0060f},
    {"Chicago", "CST6CDT,M3.2.0,M11.1.0", 41.8781f, -87.6298f},
    {"Los Angeles", "PST8PDT,M3.2.0,M11.1.0", 34.0522f, -118.2437f},
};
static const int W4L_CITY_COUNT = (int) (sizeof(w4l_cities) / sizeof(w4l_cities[0]));

// ---- alarm clock days ----
// dow_mon0: 0 = Monday ... 6 = Sunday, now. mask: bit 0 = Monday ... bit 6 = Sunday.
// The sunrise starts start_min and ends at wake_min; when that crosses midnight, the alarm belongs to the next day.
inline bool w4l_alarm_day_ok(int dow_mon0, int start_min, int wake_min, int mask) {
  const int wake_day = start_min > wake_min ? (dow_mon0 + 1) % 7 : dow_mon0;
  return ((mask >> wake_day) & 1) != 0;
}

// Flow editor: four colour choices (0 Skip, 1..8 preset colours, 9 warm white, 10 cold white) -> Yeelight style text.
// Returns "" when all four are on Skip.
inline std::string w4l_flow_text(const int c[4], int dur_ms, int bri) {
  std::string text = "0,0";
  int n = 0;
  for (int k = 0; k < 4; k++) {
    const int i = c[k];
    if (i <= 0 || i > 10)
      continue;
    int mode = 1, val = 0;
    if (i <= 8) {
      float r, g, b;
      w4l_hs_to_rgb(w4l_presets[i].hue, w4l_presets[i].sat / 100.0f, r, g, b);
      val = ((int) roundf(r * 255.0f) << 16) | ((int) roundf(g * 255.0f) << 8) | (int) roundf(b * 255.0f);
    } else {
      mode = 2;
      val = i == 9 ? 2700 : 6500;
    }
    text += "," + std::to_string(dur_ms) + "," + std::to_string(mode) + "," + std::to_string(val) + "," +
            std::to_string(bri);
    n++;
  }
  return n == 0 ? std::string() : text;
}

// ---- schedule slots ----
// "Schedule: days" select index -> day mask (bit 0 = Monday ... bit 6 = Sunday).
// 0 Every day, 1 Mon-Fri, 2 Sat-Sun, 3 Mon Wed Fri, 4 Tue Thu, 5..11 Mon..Sun alone.
inline int w4l_days_mask(int idx) {
  static const int m[] = {127, 31, 96, 21, 10, 1, 2, 4, 8, 16, 32, 64};
  return (idx >= 0 && idx < 12) ? m[idx] : 127;
}
// The slot belongs to the day its ON time falls on; an OFF time earlier than the ON time ends the previous day's slot.
inline bool w4l_sched_day_ok(int dow_mon0, int on_min, int off_min, int mask, bool is_off) {
  const int d = (is_off && off_min < on_min) ? (dow_mon0 + 6) % 7 : dow_mon0;
  return ((mask >> d) & 1) != 0;
}

// ---- quiet hours (no fault flashing) ----
// minutes of the day: is cur inside [from, to)? The window may pass midnight; from == to means "never".
inline bool w4l_in_quiet(int cur, int from, int to) {
  if (from == to)
    return false;
  return from < to ? (cur >= from && cur < to) : (cur >= from || cur < to);
}
