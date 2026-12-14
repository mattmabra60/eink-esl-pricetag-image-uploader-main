# Pico W build checklist

This is the short operational version of the personal Windows build guide.

## Hardware

- Raspberry Pi Pico W with headers and a USB data cable
- Waveshare Universal e-Paper Driver HAT Rev2.3
- Correct FPC adapter/cable for the bare panel
- Panel with a validated controller profile
- Jumper wires or a labeled harness

Set Display Config to `A / 3R` and Interface Config to `0 / 4-line SPI`.
Connect VCC and Rev2.3 PWR to Pico 3V3(OUT), not VBUS. Use a common ground.
The complete point-to-point map is in the project README.

## Software

The only software in the project is an Arduino sketch. Install the Philhower
Arduino-Pico core, select **Raspberry Pi Pico W**, and flash
`firmware/eink_pico_wifi/eink_pico_wifi.ino` through BOOTSEL. Arduino-Pico
provides Pico W Wi-Fi support through `WiFi.h`; its access-point mode supports
the direct setup network used here. See the [Arduino-Pico Wi-Fi
documentation](https://arduino-pico.readthedocs.io/en/stable/wifi.html) for
the board/core details.

## First test

Use the validated unmarked 0902 BWRY panel first. Join `ESL-Pico-W`, browse to
`http://192.168.4.1/`, choose **Border**, confirm the wiring checkbox, and send
one frame. A refresh may take about 25 seconds. Do not repeatedly send random
profiles to an unidentified panel.

The validated target is the unmarked 2.06-inch BWRY profile with the `0902 OTP`
calibration bundle. It uses display ID `131`, a `128x248` wire frame, and
four-color 2bpp packing. Do not substitute the HINK profile or a SE2206 BWR
panel.

## Recovery

If Wi-Fi does not appear, connect USB and open the Serial Monitor at 115200.
The sketch prints the active URL. If a home-network join fails, it falls back
to `ESL-Pico-W`. If the firmware itself must be replaced, hold BOOTSEL and
flash over `RPI-RP2`; this remains the reliable recovery path.

