# ESL Pico W web appliance

This is the Pico W-only version of the ESL image uploader. The Pico W serves
the browser interface, the browser converts the artwork to the display's wire
format, and the Pico W drives the Waveshare Universal e-Paper Driver HAT.

There is no Flask server, Python environment, Raspberry Pi Zero code, camera
service, desktop uploader, or host-side image library in this project.

## What you need

- Raspberry Pi Pico W with a USB data cable
- Waveshare Universal e-Paper Driver HAT Rev2.3 (or the documented compatible revision)
- A panel whose controller/profile has been validated for this driver path
- Arduino IDE with the Earle Philhower Arduino-Pico core
- A current browser

The local build guide identifies the panel currently on hand as
The supported panel profile is the unmarked 2.06-inch BWRY panel using the
upstream `0902 OTP` calibration bundle. This is a four-color profile and is
not interchangeable with the HINK SSD1680 BWR profile.

The web renderer defaults to high-quality browser scaling, perceptual palette
matching, and serpentine error-diffusion dithering. The UI also provides
ordered and flat-palette modes for comparing photographs and gradients.

## Wiring and switches

Power off before changing any wire, switch, or ribbon. Set the HAT switches to
Display Config `A / 3R` and Interface Config `0 / 4-line SPI`.

| HAT signal | Pico W | Physical pin |
|---|---:|---:|
| VCC | 3V3(OUT) | 36 |
| GND | GND | 38 |
| DIN | GP11 | 15 |
| CLK | GP10 | 14 |
| CS | GP13 | 17 |
| DC | GP14 | 19 |
| RST | GP15 | 20 |
| BUSY | GP12 | 16 |
| PWR (Rev2.3) | 3V3(OUT), shared with VCC | 36 |

Never connect HAT VCC or PWR to VBUS/5 V. The passive FPC adapter is not a
display driver; the panel must be connected through the main Waveshare driver
HAT. Insert the ribbon with the contacts facing up and never hot-plug it.

## Flash once

1. Install Arduino IDE and add the Arduino-Pico Boards Manager URL:
   `https://github.com/earlephilhower/arduino-pico/releases/download/global/package_rp2040_index.json`
2. Install `Raspberry Pi Pico/RP2040/RP2350 by Earle F. Philhower, III`.
3. Open `firmware/eink_pico_wifi/eink_pico_wifi.ino` and select `Raspberry Pi Pico W`.
4. Copy `firmware/eink_pico_wifi/secret.example.h` to
   `firmware/eink_pico_wifi/secret.h` and edit only `secret.h` with your local
   Wi-Fi values. `secret.h` is ignored by Git. Leaving the home Wi-Fi fields
   empty uses the built-in access point.
5. Hold BOOTSEL while plugging in the Pico, choose the UF2 board/`RPI-RP2`,
   and upload. The first upload must be physical USB; later display updates do
   not need Arduino IDE.

## Use the web interface

With the Pico powered:

1. Join the access-point network and use the password configured as
   `EINK_AP_PASSWORD` in your local `secret.h`.
2. Open `http://192.168.4.1/`.
3. Choose an image, use the preview, check the hardware confirmation, and
   press **Send to display**.

To use an existing 2.4 GHz network, set both `EINK_HOME_WIFI_SSID` and
`EINK_HOME_WIFI_PASSWORD` in `secret.h`, flash once, and read the assigned IP
from the Arduino Serial Monitor at 115200 baud. If the join fails, the Pico
falls back to its private access point. The Pico W supports only one of these
modes at a time.

The USB serial device may still appear as COM6 (or another port) and accepts
the framed display-ID-131 payload for recovery tools, but normal operation is
Wi-Fi-only and does not require a local server.

## Compatibility gate

This firmware contains one display path: the validated Unmarked 0902 OTP
248x128 BWRY sequence. A successful HTTP response means the Pico completed its
BUSY cycle; it does not prove a differently marked panel accepted the waveform.
Stop after a failed or garbled refresh and re-check the panel identification,
ribbon orientation, HAT revision, switches, wiring, and 3.3 V power.

Keep this appliance on a trusted local network. It has no login or TLS and must
not be port-forwarded to the internet.

