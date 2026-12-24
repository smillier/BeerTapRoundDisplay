# BeerTapRoundDisplay

A scale under the keg and a round screen on the tap that shows what you're pouring and how much is left.

| Round display | Web page |
|---|---|
| ![Round display showing beer name, IBU, ABV and 44% left](doc/display-ui-filled.png) | ![Web page with live weight, tare button and beer settings](doc/webui-home.png) |

One scale board works with two kinds of display. You choose which one in the settings, and can change your mind later.

```mermaid
flowchart LR
    CELLS["4 load cells"] --> SCALE["Scale board<br/>ESP32-C6 + HX711"]
    SCALE -->|"Wired: 8-wire cable"| WIRED["GC9A01 round panel"]
    SCALE -.->|"Bluetooth"| BT["ESP32-C3 round touch display"]
```

| | Wired (default) | Bluetooth |
|---|---|---|
| Display | Bare 1.28" GC9A01 panel | JCZN ESP32-2424S012, an all-in-one ESP32-C3 module |
| Between scale and display | 8-wire cable, kept short | Nothing, but the display needs its own USB power |
| Runs the web page, Wifi and Home Assistant | Scale board | Display |
| Zero the scale by hand | Hold `BOOT` on the scale for 2 seconds | The same, or long-press the screen |

**Status:** both firmwares compile, and KiCad's design rule check reports no errors on the board. The scale board has not been built or tested yet.

**Jump to:** [Features](#features) · [Scale board](#scale-board) · [Wiring](#wiring) · [Flashing](#flashing) · [First start](#first-start) · [Switching](#switching-between-wired-and-bluetooth) · [Calibration](#calibration) · [Home Assistant](#home-assistant) · [Security](#security)

## Features

- The display shows the beer name, colour, IBU, ABV and how much is left in the keg.
- The web page shows the live weight and lets you zero and calibrate the scale and edit the beer details.
- The web page is in English, French, Spanish and German. It follows your browser's language, and a menu at the top changes it.
- Home Assistant finds the device by itself over MQTT.
- Firmware updates work over USB-C or Wifi.
- Several scale and display pairs can share a room: a Bluetooth display stays with the first scale it finds.
- An optional NeoPixel LED on the scale shows what it is doing.
- Demo mode sweeps the gauge up and down, so you can try a screen without load cells. To turn it on, send `demo_mode=1` as a POST request to `/demo_mode`; `0` turns it off.

## Scale board

Two layers, 70 x 60 mm, with a notch under the ESP32 antenna.

| Top | Bottom |
|---|---|
| ![PCB top](hardware/pcb_top.png) | ![PCB bottom](hardware/pcb_bottom.png) |

Everything needed to order or change it is in [hardware/](hardware/):

| File | Use |
|---|---|
| [`kicad/`](hardware/kicad/) | KiCad 10 project (schematic and PCB) |
| [`Gerber_*.zip`](hardware/Gerber_BeerTapScale_wired_v1.0.zip) | Board fabrication |
| [`BOM_*.csv`](hardware/BOM_BeerTapScale_wired_v1.0.csv) | Parts list with LCSC numbers |
| [`CPL_*.csv`](hardware/CPL_BeerTapScale_wired_v1.0.csv) | Part positions for assembly |

Before ordering, check the part rotations in the manufacturer's assembly preview. The board has three fiducials (camera alignment marks) but no edge rails, which JLCPCB requires for its Standard assembly.

<details>
<summary>Schematic</summary>

[Full schematic on one page](hardware/schematic.png)

**Power and USB.** 5 V comes from the screw terminal or USB-C. D1 and D2 keep the two apart, and U2 makes 3.3 V for the ESP32 and the display. U4 protects the USB data lines from static.

![Schematic: USB-C, 5 V input and 3.3 V regulator](hardware/schematic_power.png)

**ESP32-C6**

![Schematic: ESP32-C6 module, RESET and BOOT buttons](hardware/schematic_esp32.png)

**Load cells and HX711.** The four terminals join the cells into one full bridge. Q1 supplies the HX711 and the cells with a steady 3.75 V.

![Schematic: load cell terminals and HX711](hardware/schematic_loadcells.png)

**Wired display**

<img src="hardware/schematic_display.png" alt="Schematic: display connector" width="560">

**Status LED.** U5 raises the ESP32's 3.3 V signal to the level a 5 V NeoPixel expects.

<img src="hardware/schematic_led.png" alt="Schematic: NeoPixel buffer and terminal" width="640">

</details>

## Wiring

### Power

Connect 5 V to the `5V IN` terminal, or plug in USB-C. Both can be connected at once.

### Load cells

Use four 3-wire half-bridge cells, one per terminal: `W` white, `R` red, `B` black.

Wire colours vary between suppliers, so check each cell with a multimeter. The two wires with the highest resistance between them go to `W` and `B`. The remaining one goes to `R`.

If the weight goes down when you add load, swap the red wires of `CELL 2` and `CELL 4`.

### Wired display

Skip this for a Bluetooth display, which has no wiring at all.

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

If the picture shows noise, shorten the cable or lower `TFT_SPI_HZ` in [`config.h`](firmware/include/config.h).

### Status LED (optional)

Connect one WS2812B-type NeoPixel to the `LED` terminal: `5V` to 5V, `DI` to DIN (data in), `GND` to GND.

| Colour | Wired | Bluetooth |
|---|---|---|
| Off | No power | No power |
| Blue | Starting, or waiting for Wifi | Waiting for the display |
| Green | Everything works | Display connected |
| Orange | Wifi connection lost | |
| Red | The load cells aren't answering | The load cells aren't answering |
| Purple | `BOOT` held long enough to switch, let go | The same |

If red and green are swapped, the LED uses RGB order: in [`main.cpp`](firmware/src/scale/main.cpp), call `rgbLedWriteOrdered()` with `LED_COLOR_ORDER_RGB` instead of `rgbLedWrite()`.

## Flashing

Both firmwares are in one [PlatformIO](https://platformio.org/) project, [firmware/](firmware/). Run the commands from PowerShell or cmd, since the ESP32-C6 platform doesn't build from Git Bash.

The scale board, over USB-C:

```
cd firmware
pio run -e scale-usb -t upload
pio run -e scale-usb -t uploadfs
```

The Bluetooth display, if you use one:

```
pio run -e display-usb -t upload
pio run -e display-usb -t uploadfs
```

The second upload of each pair holds the web page and beer pictures.

The two boards use different versions of the ESP32 tools. If a build fails with `TypeError` just after you change boards, run it again.

If a board isn't detected, hold `BOOT`, press `RESET`, then release `BOOT`. If it doesn't start after flashing, unplug it and plug it back in.

### Later updates, over Wifi

Upload the new `.bin` file from the web page's Settings tab, or run this from PowerShell, with `display-ota` for the Bluetooth display:

```powershell
$env:OTA_PASSWORD = "<update password>"
pio run -e scale-ota -t upload --upload-port <ip address>
```

In Bluetooth mode the scale board has no Wifi, so update it over USB-C or switch it to wired first. Update both boards together, because they need matching firmware.

## First start

**With a Bluetooth display**, first put the scale board in Bluetooth mode: hold `BOOT` for 10 seconds, until the LED turns purple, and let go. Then follow the steps below on the display. It finds the scale by itself.

**With a wired display**, follow them on the scale board.

1. Join the `TapDisplay_AP` Wifi network and enter your own Wifi details. If nobody joins within 3 minutes, the board restarts and tries again.
2. Open the serial console with `pio device monitor`. Press `RESET` if it is empty.
3. Note the IP address and the update password it prints. The user name for updates is `admin`.
4. Open `http://BeerTapDisplay.local` in a browser. If your network doesn't find that name, use `http://<ip address>`.
5. [Calibrate the scale](#calibration) and fill in the beer details.

## Switching between wired and Bluetooth

![Settings tab with the choice between the wired and the Bluetooth display](doc/webui-settings.png)

In the web page's **Settings** tab, choose the display and press **Switch and restart the scale**. Holding `BOOT` on the scale for 10 seconds does the same, and always works.

- The page you are on belongs to one display. After switching, open the other one's page: the scale board's for wired, the display's for Bluetooth.
- Each page keeps its own beer details, Wifi and Home Assistant settings.
- The zero and the calibration live in the scale board, so they stay.
- After switching to wired, unplug the Bluetooth display. Both use the name `BeerTapDisplay.local`.

To move a Bluetooth display to another scale, press **Reset pairing** in its Settings tab. Set up new pairs one at a time, so each display finds the right scale.

## Calibration

The first readings will be wrong. Open the **Calibration** tab on the web page:

1. Put the empty keg on the scale and press **Zero scale**. Wait until the reading is 0.
2. Add something you know the weight of, ideally 5 kg or more, and wait until the reading is steady.
3. Enter the real weight and press **Calibrate**.

![Calibration tab with the live reading, zero button and known weight](doc/webui-calibration.png)

Both are saved, so they survive a restart.

## Home Assistant

Enter your MQTT broker in the **Settings** tab. The keg weight, scale status, beer details and a restart button then appear in Home Assistant without further setup. Leave the host empty to turn it off.

## Security

- Firmware updates need a password. Each board makes its own on first start and prints it on the serial console. To change it, send `api_password=<new password>` as a POST request to `/api_password`, logged in with the current one.
- The rest of the web page has no login: anyone on your network can change the settings.
- The Bluetooth link isn't encrypted. In Bluetooth mode, anyone in range can connect when no display is, and then read the weight, zero or calibrate the scale, or switch it to wired.
