# ChusanIO4ino

Arduino firmware that makes real CHUNITHM air towers appear as a native SEGA IO4 board,
for use with [segatools](https://gitea.tendokyu.moe/TeamTofuShop/segatools) (CHUSAN).
No keyboard mapping is needed for the air sensors.

## AI Disclosure
Made with Claude with the help of the links provided as credits.

## Status
Confirmed working on real hardware. Built with Arduino AVR core 1.8.8.

## Features
- Six air beams reported as native IO4 inputs
- Air tower lighting (WS2811) driven by the game
- Analog, rotary and other IO4 functions stubbed
- Test / service / coin from a PC keyboard through a small helper script

## Requirements
- ATmega32U4 board: Arduino Leonardo or 5V/16MHz Pro Micro
- Adafruit NeoPixel library
- Windows, with Python 3 for the tools

## Wiring
Based on [CrazyRedMachine/ChunithmIO](https://github.com/CrazyRedMachine/ChunithmIO).
Verify your own parts with a multimeter before connecting power.

| Tower connector | Goes to |
|---|---|
| YLR-15V pin 1 (red) | Arduino 5V |
| pins 2-7 (grey) | pins 2-7 of the other tower |
| pins 8-10 (white), one tower | 8, 9, 10 |
| pins 8-10 (white), other tower | A0, A1, A2 (18, 19, 20) |
| pins 11-12 (black) | Arduino GND |
| YLR-06V yellow | 12V supply + (**never to the Arduino**) |
| YLR-06V white/striped, left / right | 5 / 6 |
| YLR-06V black | 12V supply GND and Arduino GND |

Beam order is set by `BEAM_PIN` in the sketch: `{18, 8, 19, 9, 20, 10}`.
Change it to match your wiring.

## Flashing
1. Close the Arduino IDE. Copy `boards.local.txt` next to the AVR core's `boards.txt`:
   `%LOCALAPPDATA%\Arduino15\packages\arduino\hardware\avr\<version>\`
2. Delete `%LOCALAPPDATA%\arduino\cores` and `%LOCALAPPDATA%\arduino\sketches`
   (build caches that may still hold the old USB ID).
3. Open `chuni_air_io4/chuni_air_io4.ino`, select **Arduino Leonardo**
   (also for a Pro Micro), and upload.
4. If a later upload fails, double-tap reset as the upload starts.

Remove `boards.local.txt` before flashing unrelated Leonardo projects.

## Checking the board
    python -m pip install hidapi pyserial
    python tools/io4_check.py

Expect one device, a product name starting with `I/O CONTROL BD`, and status `0x30`.

To check the sensors, open the serial monitor at 115200 and send `d`. A blocked beam
should read 1; if it reads 0, set `BEAM_BLOCKED_LEVEL = LOW`.

## segatools.ini
    [io4]
    enable=0

Keep only one `[io4]` section. Keep the Arduino off COM1 (the slider port).

## Test / service / coin
segatools stops reading these keys when `[io4]` is disabled. While playing, run:

    python tools/io4_keys.py

F1 = test, F2 = service, F3 = coin. Close the serial monitor first.

## Troubleshooting
| Problem | Check |
|---|---|
| `no HID device with VID 0CA3` | `boards.local.txt` location, then clear the build caches |
| Old device name still shown | Uninstall the device in Device Manager and replug |
| Error 6401 / `ID 0 not found` | Run `io4_check.py` |

## Credits
- [segatools](https://gitea.tendokyu.moe/TeamTofuShop/segatools): IO4 protocol and CHUNITHM input mapping
- [TASOLLER host-aprom](https://gitea.tendokyu.moe/tasoller/host-aprom): USB descriptor layout, device name and light command
- [CrazyRedMachine/ChunithmIO](https://github.com/CrazyRedMachine/ChunithmIO): air tower wiring
- [Maryushi3/ChunithmIO-Lightning-Model](https://github.com/Maryushi3/ChunithmIO-Lightning-Model): lighting pinout reference

## Disclaimer
Unofficial hobby project, not affiliated with or endorsed by SEGA. It imitates SEGA's
USB identifiers for compatibility; do not sell hardware using them. Use at your own risk.
