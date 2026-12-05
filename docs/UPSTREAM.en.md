# Aquarium Espresso C3

![Aquarium Espresso C3](screenshot.jpg)

This is the ESP32-C3 version of `Aquarium_Espresso`, an app for watching a planted tropical aquarium.
The S3 version seems to have been enjoyed by many people, ported to all sorts of devices of their choice.
The C3 version runs on an ESP32-C3 + ST7789 (320x240, landscape).
Quite a lot has been cut from the S3 version, such as halving the number of fish and dropping the screen effects, but I think it still runs without feeling out of place.

## Contents

- The background is one of seven aquarium photos, chosen at random at each boot
- The fish appear at random at each boot
- There is a secret

## Fish

Guppy

Neon tetra

Silver hatchetfish

Green spotted puffer

Sailfin molly

Platy

Aplocheilus lineatus

Nothobranchius rachovii

Black tetra

Translucent glass catfish

Corydoras

Clown loach

Amano shrimp

## Serial commands (115200bps)

| Command | What it does |
|-|-|
| `SET <1-5> <species>` | Sets which fish fill a place (e.g. `SET 1 GPY`). Takes effect from the next boot |
| `SET ALL <species1> … <species5>` | Sets all five places at once. `RND` puts a place back to random |
| `SHOW` | Shows what is set |
| `RESET` / `CLEAR` | Puts every place back to random |
| `HELP` | Lists the species codes |
| `REBOOT` | Restarts |

The settings are kept on the board (NVS).

## Wiring (ESP32-C3)

|ST7789|ESP32-C3|
|-|-|
|SCLK|D4 (GPIO6)|
|MOSI|D5 (GPIO7)|
|DC|D2 (GPIO4)|
|CS|D3 (GPIO5)|
|RST|tied to 3V3 (to use it, set `PIN_TFT_RST` to that GPIO)|
|BLK|none (this LCD's backlight is always on)|

The pins can be changed with build options (`-DPIN_TFT_SCLK=...` and so on).
Avoid GPIO9 (the BOOT button) and GPIO18/19 (USB).

## Build / flash

Settings in the Arduino IDE:

- Board: **ESP32-C3 Devkit**
- PartitionScheme: **Huge APP (3MB)**
- Library: **LovyanGFX**

It also runs on the XIAO ESP32-C3 and SuperMini-type boards. Choose the board to match.

With the command line (arduino-cli):

```
arduino-cli compile -b "esp32:esp32:XIAO_ESP32C3:CDCOnBoot=default,PartitionScheme=huge_app" Aquarium_Espresso_C3
```

## License

Copyright of this project belongs to mochimochi-man (X : @MochimochimanEX).

It is MIT licensed, so please feel free to use it.

The bundled images were generated with AI, using Grok and Gemini.
