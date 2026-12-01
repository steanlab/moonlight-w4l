# Collecting information from the stock lamp

How to read out everything useful from a Yeelight W4L Multicolor (YLQPD-0011, `yeelink.light.colore`, ESP32, 4 MB flash)
while it still runs the original firmware, before it is flashed. Russian version: `docs/stock-lamp.ru.md`.

Every command below only reads. Nothing is erased or written.

## 0. Safety and secrets

- Power the lamp from the 3.3 V of the USB serial adapter only. Never connect mains while the adapter is wired.
- A stock dump contains your WiFi name and password and the Xiaomi account tokens of the lamp. Keep it
  in a private place (not in a public repository), make two copies, and never post it. The dump is also the only way back
  to the stock firmware.
- Write down the lamp's MAC address and model before you start (section 1), so dumps of two lamps are never mixed up.

## 1. Identify the lamp

In the Yeelight app open the lamp, then the settings icon, then "Device Info". Note the model (`yeelink.light.colore`),
the MAC address and the IP address. Also open "Firmware Update" and take a screenshot with the firmware version.

## 2. Tools

You need Python 3 and `esptool` (version 5 style commands with hyphens, `read-flash`, `write-flash`). Check:

```
esptool version
python3 -m espefuse --help
```

The serial port is `/dev/ttyUSB0` on Linux, `COMx` on Windows. Replace it in the commands below.

## 3. Download mode

1. Switch the lamp's power off.
2. Connect GPIO0 to GND.
3. Switch the power on.
4. When the work is done, remove the GPIO0 link and power-cycle the lamp.

If a command says that it cannot connect, repeat steps 1 to 3 and run the command at once.

## 4. Boot log (optional, GPIO0 not grounded)

The log shows firmware and SDK versions. Power the lamp normally (GPIO0 free), then:

```
python3 -m serial.tools.miniterm /dev/ttyUSB0 115200 | tee boot-log.txt
```

Wait 10 to 20 seconds after power-up and leave with Ctrl+].

## 5. Chip information

In download mode:

```
esptool --port /dev/ttyUSB0 chip-id
esptool --port /dev/ttyUSB0 flash-id
esptool --port /dev/ttyUSB0 read-mac
```

The MAC must match the one in the app.

## 6. Full dump and eFuses

Read the whole 4 MB twice and compare the files:

```
esptool --port /dev/ttyUSB0 --baud 460800 read-flash 0x0 0x400000 stock-a.bin
esptool --port /dev/ttyUSB0 --baud 460800 read-flash 0x0 0x400000 stock-b.bin
sha256sum stock-a.bin stock-b.bin
ls -l stock-a.bin stock-b.bin
```

Both files must be exactly 4194304 bytes and have the same hash. If not, read again at `--baud 115200`.
Keep one file as `stock-<mac>-<firmware version>.bin` and delete the other.

Read the eFuses (read only, never burn anything):

```
python3 -m espefuse --port /dev/ttyUSB0 summary > efuse-summary.txt
python3 -m espefuse --port /dev/ttyUSB0 summary --format json > efuse.json
```

Keep these files together with the dump. Note whether the MAC and its CRC in the summary are reported as valid.

## 7. Problems

- "Failed to connect": GPIO0 was not grounded at power-up, or TX and RX are swapped. Repeat section 3.
- Read errors or different hashes: use a shorter USB cable, a lower `--baud`, and power the lamp only from the adapter.

## 8. What to keep

For each lamp: the dump named `stock-<mac>-<firmware version>.bin`, `efuse-summary.txt`, `efuse.json`, the optional
`boot-log.txt` and the screenshots of "Device Info" and "Firmware Update". Keep them together in one folder per lamp.

Next step: `docs/flashing.md` (connecting and flashing). What the data of the two lamps showed: `docs/hardware.md`.
