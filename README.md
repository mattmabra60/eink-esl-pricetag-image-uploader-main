# Wi-Fi E-Ink ESL Price Tag Image Uploader (Update)

This project uses a Raspberry Pi Pico W to host a wireless web interface for
uploading and editing images, converting them to a four-color e-paper format,
and displaying them on an Unmarked 2.06-inch BWRY e-paper panel. The browser
performs image scaling, perceptual color matching, and dithering, while the
Pico W sends the calibrated 0902 OTP display sequence through a Waveshare
Universal e-Paper Driver HAT.

## Instructions for Build and Use

Steps to build and/or run the software:

1. Install Arduino IDE and add the Arduino-Pico Boards Manager URL:
   `https://github.com/earlephilhower/arduino-pico/releases/download/global/package_rp2040_index.json`
2. Install `Raspberry Pi Pico/RP2040/RP2350 by Earle F. Philhower, III` and
   select `Raspberry Pi Pico W` as the board.
3. Copy `firmware/eink_pico_wifi/secret.example.h` to
   `firmware/eink_pico_wifi/secret.h`, then enter local Wi-Fi settings in
   `secret.h`. This file is ignored by Git and must not be committed.
4. Connect the Waveshare HAT to the Pico W using the wiring in the table below.
   Set Display Config to `A / 3R` and Interface Config to `0 / 4-line SPI`.
5. Open `firmware/eink_pico_wifi/eink_pico_wifi.ino`, hold BOOTSEL while
   connecting the Pico W, select the `RPI-RP2` device, and upload the sketch.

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
| PWR on Rev2.3 HAT | 3V3(OUT) | 36 |

Instructions for using the software:

1. Power the Pico W and connect to the configured home network, or connect to
   the access point configured in `secret.h`.
2. Open the URL printed by the Arduino Serial Monitor at 115200 baud. The
   default access-point address is `http://192.168.4.1/`.
3. Upload an image or create a pattern in the web interface.
4. Choose `High detail (error diffusion)` for the best photograph and gradient
   results, or compare it with the ordered and flat-palette modes.
5. Confirm the wiring and panel profile, then select **Send to display**. A full
   refresh may take up to 90 seconds.

## Development Environment

To recreate the development environment, you need the following software and/or libraries with the specified versions:

* Arduino IDE 2.x
* Earle Philhower Arduino-Pico core for the Raspberry Pi Pico W
* `WiFi.h` and `SPI.h` supplied by the Arduino-Pico core
* A current web browser with HTML5 Canvas support
* Raspberry Pi Pico W, Waveshare Universal e-Paper Driver HAT, and the validated
  Unmarked 2.06-inch BWRY 0902 OTP panel for hardware testing

## Useful Websites to Learn More

I found these websites useful in developing this software:

* [CSE 310 Module Descriptions](https://macbeth-byui.github.io/cse310-course/module_descriptions.html)
* [Arduino-Pico Wi-Fi Documentation](https://arduino-pico.readthedocs.io/en/stable/wifi.html)
* [Arduino-Pico GitHub Repository](https://github.com/earlephilhower/arduino-pico)
* [Upstream E-Ink ESL Image Uploader](https://github.com/adrian3/eink-esl-pricetag-image-uploader)
* [Pervasive Displays BWRY Technical Information](https://docs.pervasivedisplays.com/knowledge/Hardware/epd-usage/Screens/bwry/index.html)

## Future Work

The following items I plan to fix, improve, and/or add to this project in the future:

* [ ] Add a formal image comparison tool for evaluating dithering and color modes.
* [ ] Add authentication or another access-control method to the Pico web interface.
* [ ] Add support for selecting between multiple validated e-paper profiles.
* [ ] Add automated frame-packing tests and hardware-in-the-loop refresh tests.
* [ ] Improve the display preview so it more closely represents the physical panel.

