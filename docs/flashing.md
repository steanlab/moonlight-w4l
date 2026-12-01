# Connecting and flashing the lamp

How a lamp gets this firmware, how it is updated afterwards and how it is brought back. Russian version:
`docs/flashing.ru.md`. Hardware data: `docs/hardware.md`. Reading the stock lamp first: `docs/stock-lamp.md`.

## 1. How the firmware reaches the lamp

1. The firmware is built by GitHub Actions (`.github/workflows/build.yml`) when you start it by hand (Actions tab, "Run workflow"), after you have added your repository secrets.
   The job writes `secrets.yaml` from the repository secrets (`WIFI_SSID`, `WIFI_PASSWORD`, optional `WIFI_SSID_2` and
   `WIFI_PASSWORD_2`, `API_KEY`, `OTA_PASSWORD`, `FLORA_MAC`) and compiles both lamps.
2. Each lamp gives one artifact, `yeelight-w4l-1-firmware` and `yeelight-w4l-2-firmware`, with two files:
   - `...factory.bin`: the complete image (bootloader, partition table, application). It is written over the wire at
     address 0x0. Needed once per lamp, and to recover a lamp that does not start.
   - `...ota.bin`: the application only. It is uploaded with the browser (the OTA form of the lamp page, or the
     fallback access point). Used for every later update.
3. The lamp 1 file is the leader (Adaptive, Mi Flora), the lamp 2 file is the follower (see the README, section on
   leader and follower).

Project rules: one wired flash per lamp is enough. Lamp 2 is flashed over the wire only with a build that has already
run on lamp 1. `API_KEY` and `OTA_PASSWORD` must be kept outside GitHub too: without them an installed lamp can only
be changed over the wire.

## 2. What you need

- A USB serial adapter with 3.3 V levels (CP2102, CH340, FT232 and similar). Not 5 V.
- Python 3 with `esptool` version 5 (commands with hyphens) and `espefuse`.
- Thin wires or test clips for the lamp pads.
- The lamp opened so that the driver board is reachable (the module sits on the driver board, see the photos).

## 3. Wiring

The UART pads are on the **bottom side of the driver board**, the side that faces away from the ESP32 module:

![Driver board bottom side with the UART pads](img/board-driver-bottom-uart-pads.jpg)

| Adapter | Lamp pad (silkscreen) | ESP32 pin |
|---|---|---|
| GND | GND (two pads marked GND, either one) | GND |
| 3V3 | 3V3 (right edge of the board) | 3V3 |
| RX | TX | GPIO1, U0TXD |
| TX | RX | GPIO3, U0RXD |
| none | IO0, to GND for download mode | GPIO0 |
| none | EN (optional, the reset pin of the module) | EN |

In the photo the red dots show the pads used so far: TX and RX (the arrows say which adapter pin goes there), GND, 3V3 and
IO0 (to GND). The other pads on the board are the LED outputs (`B`, `G`, `R`, `W`, `C`, `C0`, `LED+`).

**Safety.** The lower part of this board is the mains side: the wires `N` and `L` and the bridge rectifier `BD1`.
The power supply of the lamp is probably not isolated from the mains, so treat the whole board as live. The lamp must be unplugged from the mains for the whole
time. Power it only from the 3.3 V of the adapter and do not touch the lower half of the board while anything is
connected to the mains.

The ESP32 module draws more current than a bare module while the WiFi transmits. If the connection drops or the lamp
resets in the middle of a write, power it from a stronger 3.3 V source.

## 4. Download mode

1. Power off the lamp (remove 3V3).
2. Connect GPIO0 to GND.
3. Power on (connect 3V3).
4. When you are done, remove the GPIO0 link and power-cycle the lamp.

Check the connection:

```
esptool --port /dev/ttyUSB0 flash-id
```

The expected answer is a 4 MB flash with manufacturer 68 and device 4016, and the MAC of the lamp. If it cannot
connect, repeat steps 1 to 3 and run the command at once.

## 5. Backup of the stock firmware

Before anything is erased, take a full dump and the eFuses as described in `docs/stock-lamp.md`. The dump is the
only way back to the stock firmware and it holds the stock settings of this lamp.

## 6. Wired flash

Download the artifact of the build that you want and unpack it. In download mode:

```
esptool --port /dev/ttyUSB0 erase-flash
esptool --port /dev/ttyUSB0 --baud 460800 write-flash 0x0 yeelight-w4l-2-factory.bin
```

Use the real file name from the artifact (`yeelight-w4l-1-...` for lamp 1, `yeelight-w4l-2-...` for lamp 2).
`write-flash` checks the written data by itself ("Hash of data verified"). The eFuses are not touched. Check them while
GPIO0 is still grounded and compare with the dump:

```
python3 -m espefuse --port /dev/ttyUSB0 summary > efuse-after.txt
diff <(grep -v Connecting efuse-summary.txt) <(grep -v Connecting efuse-after.txt)
```

The diff must be empty. Then remove the GPIO0 link and power-cycle the lamp.

## 7. First start

1. For about one second the lamp lights white before the firmware starts (driver pins while the chip boots).
2. The lamp joins WiFi from the secrets. Open its address in a browser (`http://<address>/`, user `admin`, password
   `OTA_PASSWORD`). The address of a lamp that had the same MAC before is usually the same. If it is not known, read it from the router or
   watch the serial log: `python3 -m serial.tools.miniterm /dev/ttyUSB0 115200` (GPIO0 free).
3. If no network can be reached, after about 90 seconds the lamp opens its access point `yeelight-w4l-N-fallback`
   (password `OTA_PASSWORD`), page at `http://192.168.4.1/`.
4. Check on the page: "Firmware version", the light reacts, "Status" is OK. On lamp 2 also check "Follow partner".
5. The first start applies the default state once (4000 K, 100 %).

## 8. Updating over the air

1. Download the artifact, take `...ota.bin`.
2. Open the lamp page and the "OTA Update" form at the bottom, choose the file, press Update.
3. Do not cut the power while it uploads. The lamp restarts by itself, the page returns after about a minute.

Entities that were renamed in a release lose their saved value (ESPHome keys them by name), so set such switches again
after the update.

## 9. Recovery

- The lamp does not join WiFi: use the fallback access point (section 7, step 3), or the setup mode (README).
- The page is gone, the lamp boots in a loop or does not start: flash `...factory.bin` again over the wire (section 6).
- You want the stock firmware back: in download mode write the dump of this same lamp:

```
esptool --port /dev/ttyUSB0 erase-flash
esptool --port /dev/ttyUSB0 --baud 460800 write-flash 0x0 stock-lamp-dump.bin
```

Then remove the GPIO0 link and power-cycle. In the Yeelight app remove the lamp and add it again if it is not found.
Use only the dump of the same lamp: it holds the identity of that lamp.

## 10. Problems

- "Failed to connect": GPIO0 was not grounded when the power came on, TX and RX are swapped, or the ground is missing.
- Write errors or a reset in the middle of the write: shorter wires, a lower `--baud 115200`, a stronger 3.3 V supply.
- The lamp resets again and again after a wired flash: a likely cause is a build without the MAC CRC bypass (before
  release 1.0.5). The serial log shows the reason (`python3 -m serial.tools.miniterm /dev/ttyUSB0 115200`).
