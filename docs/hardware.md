# Hardware of the lamp

Everything here was read from two lamps while they still ran the stock firmware: the flash dump, the eFuses and
the boot log of each. Lamp 1 and lamp 2 are the same hardware with the same stock firmware, only the per-chip data
differ. Russian version: `docs/hardware.ru.md`. How the data was collected: `docs/stock-lamp.md`.

## Summary

| Item | Value |
|---|---|
| Product | Yeelight Smart LED Bulb W4 lite multicolor, YLQPD-0011, MIoT model `yeelink.light.colore`, PID 8542 |
| Module | ESP-WROOM-32D (label), PCB antenna, on the driver board; the MAC of lamp 1 is printed on its label |
| SoC | ESP32, silicon revision v1.0, 40 MHz crystal, 240 MHz rated |
| Cores | One: the APP CPU is disabled in the eFuses (`DISABLE_APP_CPU`) |
| Package code | 3 (`CHIP_PACKAGE`), esptool reports "Unknown ESP32" |
| Flash | 4 MB, manufacturer ID 0x68, device 0x4016, 3.3 V, DIO mode, 40 MHz |
| Security | No secure boot, no flash encryption, JTAG and UART download enabled |
| Radio | WiFi b/g/n 2.4 GHz and Bluetooth LE (Bluetooth is not disabled in the eFuses) |
| Light | Warm white, cold white, red, green and blue LEDs on 5 PWM channels |

## Boards

The lamp has two boards: a round LED board and a driver board with the ESP32 module. The photos are of one of the two lamps (the MAC
and the QR code on the module label are blacked out). The markings were read from the photos and are not
verified against datasheets.

**LED board**, marked `A60EUA2-W-8W V2.0`. An outer ring of numbered LEDs (1 to 18) with warm and cool tones, and inside
it red (20 to 23) and green (24 to 27) LEDs, with four more LEDs (28 to 31) next to them. `CN2` is an 8 pin connector
to the driver board, `U1` is an 8 pin IC on this board (the marking looks like BP57..). The pads `e f g` are not populated.

![LED board](img/board-led-front.jpg)

**Driver board**, top side. Mains input wires `N` and `L` on the left, the module with its antenna on the right, `U3`
(8 pin IC, marking looks like BP5711) and the pin header `CN1` below the module.

![Driver board, top](img/board-driver-top.jpg)

![ESP-WROOM-32D module, close up](img/board-module-closeup.jpg)

**Driver board**, bottom side: the UART pads (`TX`, `RX`, `GND`, `3V3`, `IO0`, `EN`), the LED output pads (`B`, `G`,
`R`, `W`, `C`, `C0`, `LED+`) and the mains side with the bridge `BD1`. How to connect it: `docs/flashing.md`.

![Driver board, bottom, UART pads](img/board-driver-bottom-uart-pads.jpg)

## The two lamps

| | Lamp 1 | Lamp 2 |
|---|---|---|
| WiFi MAC (eFuse MAC) | cc:b5:d1:xx:xx:xx | 7c:c2:94:xx:xx:xx |
| MAC CRC in the eFuse | invalid (0x4d stored, 0x64 calculated) | invalid (0x95 stored, 0xaa calculated) |
| `ADC_VREF` | 1072 | 1128 |
| `CLK8M_FREQ` | 49 | 48 |
| Role in this project | leader (`yeelight-w4l-1.yaml`) | follower (`yeelight-w4l-2.yaml`) |

Both lamps have a wrong CRC8 on the factory MAC. The ESP-IDF default MAC read stops on that, so the firmware bypasses
the CRC check (added in release 1.0.5). Lamp 2 needs the same bypass as lamp 1.

eFuse block 3 holds a printable 16 character string in its last bytes. It looks like a per-device secret of the stock
firmware. It is not used by this firmware and must not be published. Flash erase does not touch the eFuses.

## LED driver

The five LED channels are driven by the ESP32 LEDC peripheral directly. The pins and settings come from the
stock settings in the flash (`app_data.ledc_dl` and `app_data.ledc_rgb`), identical on both lamps:

| Group | Pins | Stock value | Meaning |
|---|---|---|---|
| White (`ledc_dl`) | GPIO19 warm, GPIO21 cold | `0,1,0,0,12,5000,0,1,4096,0,19,21` | 12 bit, 5000 Hz |
| RGB (`ledc_rgb`) | GPIO23 red, GPIO26 green, GPIO27 blue | `2,3,4,0,0,12,5000,1,1,4096,0,23,26,27` | 12 bit, 5000 Hz |

The colour temperature table (`app_data.light_data_dual`, 14 points from 2700 K to 6500 K, then two end records), the RGB
calibration (`app_data.light_data_rgb`: matrix, LED chromaticities, luminance and minimum duty) and the transition
managers (`trans_manager_dl`: minimum brightness 7 %, `trans_manager_rgb`: 5 %) were compared value by value
between the two lamps and are identical. So the one table in `components/w4l_light/w4l_math.h` is right for both
lamps. Other stock settings: colour temperature range 2700 to 6500 K with default 4000 K, default transition 500 ms,
delay-off 15 minutes.

## Stock firmware

| Item | Value |
|---|---|
| Application | `miio_app`, built 21 Jul 2022 19:28, MIIO APP VER 2.1.7_0009, architecture build `esp32_mi2x` |
| SDK | Yeelink build of ESP-IDF with the Xiaomi `miio_sdk`, HomeKit (HAP) 4.0, `ARCH VER b655fa8` |
| Cloud | Mijia cloud (`ots`, TLS connection to Xiaomi servers) and the Mi Home MIoT spec |
| Local | Yeelight LAN protocol (discovery message `yeelight://`) and Apple HomeKit (software token authentication) |
| Bluetooth | Mi BLE gateway (`mible_gateway_init`) |

The version is from the boot banner of lamp 1. The firmware regions of lamp 2 (bootloader, partition table,
`phy_init`, both OTA slots, `test`) are byte for byte the same as in the lamp 1 dump, so lamp 2 runs the same version.
Only the per-device areas differ: `nvs`, `factory_nvs`, `minvs`, the coredump and the Wi-Fi calibration.

## Stock flash layout (4 MB)

| Name | Type | Offset | Size | Content |
|---|---|---|---|---|
| bootloader | | 0x1000 | | second stage bootloader, DIO, 40 MHz, 4 MB |
| partition table | | 0x8000 | | |
| `nvs` | data nvs | 0x009000 | 16 KB | namespaces `phy`, `misc`, `nvs.net80211`, `hap_main` |
| `otadata` | data ota | 0x00d000 | 8 KB | boot slot selector |
| `phy_init` | data phy | 0x00f000 | 4 KB | RF calibration |
| `miio_fw1` | app ota_0 | 0x010000 | 1920 KB | application (about 1.5 MB used) |
| `miio_fw2` | app ota_1 | 0x1f0000 | 1920 KB | application copy for updates |
| `test` | app test | 0x3d0000 | 76 KB | small test application image |
| `mfi_p` | data 0x82 | 0x3e3000 | 4 KB | empty, HomeKit hardware authentication is not used |
| `factory_nvs` | data nvs | 0x3e4000 | 16 KB | namespace `hap_setup`: HomeKit setup data (secret) |
| `coredump` | data coredump | 0x3e8000 | 64 KB | crash dump |
| `minvs` | data 0xfe | 0x3f8000 | 16 KB | Xiaomi key value store: light settings above, WiFi name and password, cloud tokens (secret) |

This firmware replaces the whole layout: the ESPHome factory image brings its own bootloader, partition table
and application, so after the wired flash none of the stock partitions remain, and the stock settings are gone with
them (the dump is the only copy).

## Boot log of lamp 2 (stock)

- The lamp joined the 2.4 GHz WiFi at signal level -52 dBm and took an address by DHCP. The login to the Mijia cloud
  succeeded after several TLS timeouts.
- HomeKit starts with "Accessory is not Paired with any controller". HomeKit identifiers are in `factory_nvs`.
- The lamp warns about missing memory while scanning WiFi (`no mem for ap info entry`). The stock firmware is
  tight on heap, this firmware has about 140 KB free (see the status page).
- `phy_init: saving new calibration data because of checksum failure`: the RF calibration is recreated on each boot,
  it is not a fault.

## What is not published

The full dumps of the stock firmware, the eFuse summaries and the boot logs are not in this repository. They contain
the WiFi credentials, Xiaomi tokens, HomeKit setup data, the eFuse block 3 string and the device ids of the lamps, and
the stock firmware is the property of the manufacturer. Everything above was read from the dumps of two lamps. Take
the dump of your own lamp (`docs/stock-lamp.md`) and keep it private.
