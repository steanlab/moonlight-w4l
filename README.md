# moonlight-w4l

[Русский](README.ru.md) | **English**

![ESPHome](https://img.shields.io/badge/ESPHome-firmware-000000?logo=esphome&logoColor=white)
![ESP32](https://img.shields.io/badge/ESP32-W4L-E7352C?logo=espressif&logoColor=white)
![Lamp](https://img.shields.io/badge/Yeelight-W4L%20YLQPD--0011-lightgrey)
![HA](https://img.shields.io/badge/Home%20Assistant-native%20API-18BCF2?logo=homeassistant&logoColor=white)
![Wired flash](https://img.shields.io/badge/First%20flash-wired%20(mains%20risk)-red)
[![License](https://img.shields.io/badge/License-MIT-green)](LICENSE)

Custom ESPHome firmware for the Yeelight Smart LED Bulb W4L Multicolor (YLQPD-0011, ESP32).
Two lamps: `yeelight-w4l-1.yaml` (leader) and `yeelight-w4l-2.yaml` (follower).

This is an independent project, not affiliated with Yeelight or Xiaomi. Flashing needs the lamp opened, and the driver
board carries mains voltage: read `docs/flashing.md` first, you do it at your own risk. License: MIT.

## Documentation

- `docs/hardware.md`: chip, flash, eFuses, LED pins, stock firmware and its flash layout.
- `docs/flashing.md`: connecting a lamp, the wired flash, updates over the air, recovery.
- `docs/stock-lamp.md`: reading a stock lamp (dump, eFuses) before it is flashed.

## Secrets

Build secrets (WiFi, API key, OTA password, sensor MAC) are never stored in the repository. On GitHub add them as
repository secrets, for a local build copy `secrets.yaml.example` to `secrets.yaml`. The file explains every key,
including how to make `API_KEY` (`openssl rand -base64 32`). Firmware built with your secrets contains them, so do not
share the built `*.bin` files. Do not add real secrets to a public repository or build there: anyone signed in to
GitHub can download the artifacts of a public repository. In your fork the workflow starts by hand (Actions tab, "Run
workflow"). GitHub keeps Actions switched off in a new fork until you enable them on the Actions tab.

## Power-on behaviour and quick switch cycles

The lamp counts how many times the power was applied in a row. The counter is reset
about 5 seconds after the lamp has finished starting (roughly 8 seconds after power is
applied). Only switching the mains power counts. Buttons and switches in the web
interface do not.

| Power-on number in a row | What the lamp does |
|---|---|
| 1 (normal start) | Follows the "Power-on state" select, see below |
| 2 | Turbo light: 4500 K, 100 %, Adaptive is switched off |
| 3 | Very dim night light: 2700 K, 2 %, Adaptive is switched off |
| 4 | WiFi setup mode (experimental), see below |
| 5 and more | Reset of the lamp settings, see below |

For the numbers 2 to 5 switch the power off and on again within about 5 seconds after
the previous power-on. If you wait longer, the next power-on is number 1 again. To avoid
triggering these modes by accident while testing, wait at least 10 seconds between
switching the lamp off and on.

**"Power-on state" select (number 1):**

- "Last state" (default): the lamp comes back as it was before the power was cut.
- "Default state": the lamp turns on with the saved default (factory value 4000 K, 100 %). The default is set with the "Save current state as default" button.
- "Off": the lamp stays off.

The very first start after flashing always applies the default state once.

**Reset (5 power-ons in a row)** restores the default state (4000 K, 100 %), sets
"Power-on state" to "Last state", switches off Adaptive and Schedule, clears the sleep
timer and restores the default Flow steps. WiFi settings and passwords are not changed.

**White flash at power-on:** for about one second after power is applied the lamp lights
white before the firmware starts. This comes from the driver pins while the chip boots
and cannot be removed in software.

## WiFi networks and setup mode

The firmware knows up to two WiFi networks from the repository secrets `WIFI_SSID` / `WIFI_PASSWORD`
and the optional `WIFI_SSID_2` / `WIFI_PASSWORD_2` (leave the second pair empty if not needed).
The lamp joins the best one it can reach.

If no network can be reached, after about 90 seconds the lamp opens its own access point
`yeelight-w4l-N-fallback` (password = `OTA_PASSWORD`). Connect to it with a phone, a page opens
(or go to `http://192.168.4.1/`), where a new network can be chosen. A new firmware can also be
uploaded there with the browser (`*ota.bin`), so the lamp can always be recovered without wires.

**Setup mode (4 power-ons in a row, experimental, not yet tried on a lamp):** the lamp flashes magenta
four times, drops its networks for this run and opens the access point. If no network is chosen within 15
minutes the lamp restarts. The mode does not save anything by itself: after a power cycle the lamp uses the
networks of the firmware again. Whether a network entered in the portal survives a restart while the firmware
has its own networks is not verified.

## Switches instead of buttons

"Night light", "Sunrise now" and "Notify" are switches and show their state: on while active, and switching off
stops them. "Night light" is on while the lamp shows the night light (2700 K, 1 %) and turns off when anything
else changes the lamp.

## Fault indication

The lamp signals faults with short coloured flashes and then returns to its previous state. It does it only
while it is on, repeats every 10 minutes (the number "Fault indication interval") while the fault lasts, and never
flashes brighter than the lamp is now (at most 60 %, at least 5 %). No signal during "Sunrise", the "Insect lure"
scene, a running effect or "Notify". The signal is local: the leader does not copy it to the partner lamp.
The switch "Fault indication" turns it off. The text sensor "Status" shows the reason in the web interface, "Last
reset reason" shows why the chip last restarted.

| Colour | Flashes | Meaning |
|---|---|---|
| Red | 1 | No WiFi for more than 90 seconds |
| Red | 3 | The chip restarted after a fault (crash, watchdog, power dip), for 30 minutes after the start |
| Yellow | 1 | Time is not synchronised (schedules, Sunrise and Wind-down do not work) |
| Yellow | 2 | The Mi Flora has been silent for more than 15 minutes (only if it was heard since the start) |
| Yellow | 3 | The partner lamp has not been heard for 5 minutes (follower only, "Follow partner" on) |
| Green | 1 | Everything is back to normal |
| Magenta | 4 | WiFi setup mode started (4 quick power-ons) |

If several faults exist, the most serious colour is shown. A frozen or boot-looping chip cannot signal anything.
The "Test GPIO" lights are removed: pins 19 warm, 21 cold, 23 R, 26 G, 27 B.

## Diagnostic values

The web interface shows chip values in the "Diagnostic" group: free heap, the lowest free heap since boot, the
largest free block (all in MB), heap fragmentation, the longest main-loop time, CPU frequency (MHz) and the chip
temperature (approximate: the on-chip sensor of the old ESP32 is crude, use it for trends only). There is no temperature
sensor for the LED board in this lamp as far as the stock firmware shows.

## Plain lamp

The switch "Plain lamp" turns the lamp into an ordinary one: Adaptive, Wind-down, daytime boost, Schedule, Sunrise
schedule, the sleep timer and the scene are switched off, the lamp lights 3000 K at full brightness, and the
power-on state is set to "Default state" with the same values, so it comes back like that after a power cut.
Switching it off puts the automatic functions, "Power-on state" and the default state back as they were before.
If one of the automatic functions is switched on by hand while it is on, the switch shows "off". It is a
per-lamp switch: the follower lamp has its own, and it copies the light of the leader as usual.

## Manual control

Colour temperature, colour and brightness can be set by hand with these entities (they work on any page, also
where the "Light" entity shows no colour controls):

- "Manual: brightness" 1 to 100 %,
- "Manual: colour temperature" 2700 to 6500 K (white light),
- "Manual: hue" 0 to 360 degrees and "Manual: saturation" 0 to 100 % (colour light, full colour intensity,
  the brightness comes from "Manual: brightness"),
- "Colour preset": Red, Orange, Yellow, Green, Cyan, Blue, Purple, Pink in one step. It shows "Custom" when the
  colour is none of them.

The sliders always show the real state of the lamp, also after a change by a scene, the wall switch or the
partner lamp. A move is sent to the lamp when the slider stops for a moment, so dragging does not flood the lamp.
The first move switches "Manual mode" on: Adaptive, Wind-down, daytime boost, Schedule and Alarm (sunrise) are
switched off, because they would change the light again. Switching "Manual mode" off puts them back as they were.
"Manual mode" and "Plain lamp" exclude each other: starting one ends the other. The follower lamp has its own
sliders, and while "Follow partner" is on, the next command of the leader replaces what was set by hand.

## Wake-up days

"Alarm (sunrise)" wakes you on the days whose switch is on: "Alarm day: Mon" to "Alarm day: Sun" (all on by
default). The day is the day of the wake-up time: a sunrise that starts before midnight and ends after it belongs
to the next day.

## Flow

The "Flow" group makes a colour cycle of up to four colours: "Flow: colour 1" to "Flow: colour 4" (a preset colour,
"Warm white", "Cold white" or "Skip"), "Flow: step time" (0.5 to 60 s per colour, the lamp fades into each colour)
and "Flow: brightness". "Flow: start" runs it, "Flow: stop" ends it (choosing another light effect does the same).
A change of any field applies at once, also while the Flow runs. At least one colour must not be "Skip", otherwise the
last Flow stays. "Flow: steps (advanced)" is the same cycle as a Yeelight style text; it is rewritten by the fields above.
The Flow is not saved as the lamp state, after a restart the lamp starts as set in "Power-on state". Earlier
versions had this text as "Flow"; the old text is not taken over.
On a pair, the follower runs the leader's colours, step time and brightness (the settings of the leader are copied with
every command and when they change); the fields of the follower itself do not matter while "Follow partner" is on.

## Several schedules

"Schedule", "Schedule 2" and "Schedule 3" each have a switch, "on at", "off at" and "days" (Every day, Mon-Fri,
Sat-Sun, Mon Wed Fri, Tue Thu or one day). The day is the day of the "on" time: with "on 22:00, off 02:00" and Mon-Fri,
the lamp goes off at 02:00 after Friday as well. If two slots fire in the same minute, the first one wins. "Manual mode"
and "Plain lamp" switch all three slots off and put them back as they were; "Reset automation" only switches them off.
On a pair, set the schedules on the leader: the follower copies every command of the leader, including the 30 s fade. A
schedule that is also on in the follower would switch that lamp by itself.

## Location

The select "Location" sets the time zone (with daylight saving time) and the coordinates used for the sun
(Adaptive without the Mi Flora, Sunrise). "Firmware default" keeps what the yaml file says. The choice is kept in
flash. The list is in `common/w4l_adaptive.h` (`w4l_cities`) and in the options of the select in
`common/features.yaml`; both lists must stay the same.

## Lamp label

The text "Lamp label" (up to 32 characters) is kept in flash and shown in the first line of every boot in the event
log. The network name and the page title are fixed at build time (`name` and `friendly_name` in the yaml file).

## Small helpers

- "Identify": the lamp flashes cyan 5 times (also when it is off), then it is as before. The flashing is local.
  On the leader, "Identify partner" makes the follower lamp flash (leader to follower only).
- "Sleep timer: left" (Diagnostic): minutes left of the sleep timer. "Off in 30 min" starts it with one touch.
- "Reset automation": switches off Adaptive, Wind-down, daytime boost, Schedule, Alarm (sunrise), the sleep timer
  and the scene, and clears "Plain lamp" and "Manual mode" without restoring anything. The light stays as it is.
- Scenes "User A" and "User B" in the "Scene" select: "Save scene A" / "Save scene B" keep the current light
  (white, colour and brightness) in flash. Until you save, A is 2700 K at 40 %, B is 5000 K at 100 %.
- "Fade time" (0 to 5 s, default 0.5 s): the fade of commands that give no time themselves.
- "Chip hot" appears in "Status" above "Chip temperature warning at" (default 90 C, falls away 5 C lower). It only
  shows in the text: the lamp does not flash for it. The on-chip sensor is crude, so set it above the usual value.
- "Lit hours" (Diagnostic): how long the lamp has been lit. It is saved every 10 lit minutes, so a power cut can lose
  up to 10 minutes of the count.

## Go to sleep, Light timer, Quiet hours

- Switch "Go to sleep": the light fades over "Go to sleep: duration" minutes (5 to 120, default 30) to 2700 K at half
  of the present brightness, then down to 1 %, then off (50 % / 40 % / 10 % of the time). If the lamp is off, it
  starts from 30 %. It switches Adaptive off. A manual change of the lamp, or switching it off, stops it.
- Switch "Light timer": after "Light timer: minutes" (1 to 180, default 10) the lamp blinks blue 3 times, repeated 3
  times 8 s apart, then the light is as before. "Light timer: left" (Diagnostic) shows the minutes left.
- "Quiet hours" (default on, 22:00 to 07:00, set with "Quiet hours: from" and "Quiet hours: to"): the lamp does not
  flash for faults in this time. The "Status" text and the event log still show them.

## Page layout

The web page is split into groups (the order of the groups and of the entries in them is set in `common/base.yaml`
and by `sorting_weight` of each entity): Status, Light (the lamp, the manual sliders, "Colour preset", "Scene",
"Night light"), Flow (the colour editor), Modes ("Adaptive", "Manual mode", "Plain lamp"), Timers, Alarm ("Alarm (sunrise)", "Wake-up at",
"Sunrise: duration", the days, "Sunrise now"), Schedule (three slots, also "Wind-down" and "Bedtime") and Lamp (location, label, fade
time, power-on state, saved scenes, resets, partner, restart). Settings and diagnostics that are not in a group stay
in their own "config" and "diagnostic" lists. "Wake-up at" is also the wake-up time of "Wind-down".
