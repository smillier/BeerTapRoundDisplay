# BeerTapRoundDisplay, wired version

A scale under the keg and a round screen on the tap. One board in the scale does everything: an ESP32-C6 reads four load cells through an HX711 and drives a GC9A01 round display over an 8-wire cable.

![The wired PCB, top side](wired-esp32c6/PCB/pcb_top.png)

**Status:** the firmware compiles and KiCad's design rule check reports no errors or warnings, but no board has been built or tested yet.

This branch is separate from [`master`](../../tree/master), which holds the two-board Bluetooth version. The original 2022 ESP32 project is [further down](#original-2022-version).

**Jump to:** [Features](#features) · [Schematic](#schematic) · [PCB](#pcb) · [Wiring](#wiring) · [Firmware](#firmware) · [Calibration](#calibration)

## Features

| Round display | Web page |
|---|---|
| ![Round display showing beer name, IBU, ABV and 44% left](doc/display-ui-filled.png) | ![Web page with live weight, tare button and beer settings](doc/webui-home.png) |

Both pictures come from the Bluetooth version, which uses the same screen and web page.

- The display shows the beer name, colour, IBU, ABV and how much is left in the keg.
- The web page shows the live weight and lets you zero and calibrate the scale and edit the beer details.
- Home Assistant finds the device by itself over MQTT once you enter your broker in the Settings tab.
- Firmware updates work over USB-C or Wifi.
- An optional NeoPixel LED shows that the board has power, and the state of the Wifi and the scale.
- Demo mode sweeps the gauge up and down, so you can try the screen without load cells. To turn it on, send `demo_mode=1` as a POST request to `/demo_mode`; `0` turns it off.

This version has no touchscreen. To zero the scale by hand, hold `BOOT` for 2 seconds and let go, or use **Tare scale** on the web page.

## Schematic

[Full schematic on one page](wired-esp32c6/PCB/schematic.png)

### Power and USB

5 V comes from the screw terminal or USB-C. Diodes D1 and D2 keep the two apart, and U2 makes 3.3 V for the ESP32 and the display. U4 protects the USB data lines from static.

![Schematic: USB-C, 5 V input and 3.3 V regulator](wired-esp32c6/PCB/schematic_power.png)

### ESP32-C6

![Schematic: ESP32-C6 module, RESET and BOOT buttons](wired-esp32c6/PCB/schematic_esp32.png)

### Load cells and HX711

The four terminals join the cells into one full bridge. Q1 supplies the HX711 and the cells with a steady 3.75 V.

![Schematic: load cell terminals and HX711](wired-esp32c6/PCB/schematic_loadcells.png)

### Display

<img src="wired-esp32c6/PCB/schematic_display.png" alt="Schematic: display connector" width="560">

### Status LED

U5 raises the ESP32's 3.3 V signal to the level a 5 V NeoPixel expects.

<img src="wired-esp32c6/PCB/schematic_led.png" alt="Schematic: NeoPixel buffer and terminal" width="640">

## PCB

Two layers, 70 x 60 mm, with a 19.9 x 6.3 mm notch under the ESP32 antenna.

| Top | Bottom |
|---|---|
| ![PCB top](wired-esp32c6/PCB/pcb_top.png) | ![PCB bottom](wired-esp32c6/PCB/pcb_bottom.png) |

Everything needed to order or change the board is in [wired-esp32c6/PCB/](wired-esp32c6/PCB/):

| File | Use |
|---|---|
| [`kicad/`](wired-esp32c6/PCB/kicad/) | KiCad 10 project (schematic and PCB) |
| [`Gerber_*.zip`](wired-esp32c6/PCB/Gerber_BeerTapScale_wired_v1.0.zip) | Board fabrication |
| [`BOM_*.csv`](wired-esp32c6/PCB/BOM_BeerTapScale_wired_v1.0.csv) | Parts list with LCSC numbers |
| [`CPL_*.csv`](wired-esp32c6/PCB/CPL_BeerTapScale_wired_v1.0.csv) | Part positions for assembly |

Before ordering, check the part rotations in the manufacturer's assembly preview.

## Wiring

### Power

Connect 5 V to the `5V IN` terminal, or plug in USB-C. Both can be connected at once.

### Display

| Terminal | GC9A01 pin | ESP32-C6 |
|---|---|---|
| BLK | BLK | GPIO23 |
| CS | CS | GPIO22 |
| DC | DC | GPIO21 |
| RES | RES | GPIO20 |
| SDA | SDA | GPIO19 |
| SCL | SCL | GPIO18 |
| 3V3 | VCC | |
| GND | GND | |

Keep the cable short. If the picture shows noise, lower `TFT_SPI_HZ` in [`config.h`](wired-esp32c6/include/config.h).

### Status LED (optional)

Connect one WS2812B-type NeoPixel to the `LED` terminal:

| Terminal | NeoPixel |
|---|---|
| 5V | 5V |
| DI | DIN (data in) |
| GND | GND |

| Colour | Meaning |
|---|---|
| Off | No power |
| Blue | Starting, connecting to Wifi, or waiting for you on `TapDisplay_AP` |
| Green | Everything works |
| Orange | Wifi connection lost |
| Red | The scale isn't answering |

The colours are set in `updateStatusLed()` in [`main.cpp`](wired-esp32c6/src/main.cpp). If red and green are swapped, the LED uses RGB order: call `rgbLedWriteOrdered()` with `LED_COLOR_ORDER_RGB` instead.

### Load cells

Use four 3-wire half-bridge cells, one per terminal: `W` white, `R` red, `B` black.

Wire colours vary between suppliers, so check each cell with a multimeter. The two wires with the highest resistance between them go to `W` and `B`. The remaining one goes to `R`.

If the weight goes down when you add load, swap the red wires of `CELL 2` and `CELL 4`.

## Firmware

The firmware is a [PlatformIO](https://platformio.org/) project. Run these commands from PowerShell or cmd, since the ESP32-C6 platform doesn't build from Git Bash.

### First flash, over USB-C

```
cd wired-esp32c6
pio run -e esp32-c6-usb -t upload
pio run -e esp32-c6-usb -t uploadfs
```

The second upload holds the web page and beer pictures.

If the board isn't detected, hold `BOOT`, press `RESET`, then release `BOOT`.

### First start

1. Join the `TapDisplay_AP` Wifi network and enter your own Wifi details. If nobody joins within 3 minutes, the board restarts and tries again.
2. Open the serial console with `pio device monitor`. Press `RESET` if it is empty.
3. Note the IP address and the update password it prints.
4. Open `http://BeerTapDisplay.local` in a browser. If your network doesn't find that name, use `http://<ip address>`.

### Later updates, over Wifi

Upload the new `.bin` file from the web page's Settings tab, or run this from PowerShell:

```powershell
$env:OTA_PASSWORD = "<update password>"
pio run -e esp32-c6-ota -t upload --upload-port <ip address>
```

The user name for updates is `admin`.

## Calibration

The first readings will be wrong, because the starting factor comes from the old hardware. Open the **Calibration** tab on the web page:

1. Put the empty keg on the scale and press **Zero scale**. Wait until the reading is 0.
2. Add something you know the weight of, ideally 5 kg or more, and wait until the reading is steady.
3. Enter the real weight and press **Calibrate**.

The zero and the calibration are both saved, so they survive a restart.

## Original 2022 version

The other folders hold the first version, built around an ESP32, an HX711 module and a GC9A01 display: firmware in `src/`, `include/` and `data/`, 3D-printed parts in `Case/`, and the board in `PCB/`.

<details>
<summary>Photos, schematic and PCB</summary>

![3D render of the original display](doc/render1.png)
![Original level screen](doc/LevelScreen.jpg)
![Original build](doc/IMG_20220629_183823.jpg)
![Original build](doc/IMG_20220629_185508.jpg)
![Original build](doc/IMG_20220629_192014.jpg)
![Original schematic](doc/schema.png)
![Original PCB](doc/PCB.png)

</details>
