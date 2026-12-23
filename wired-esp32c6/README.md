# BeerTap wired version

One board in the scale does everything. An ESP32-C6 reads four load cells through an HX711 and drives a bare GC9A01 round display over an 8-wire cable. There is no Bluetooth link and no second microcontroller.

**Status:** the firmware compiles and the PCB has no unconnected nets, but no board has been built or tested yet. KiCad's design rule check still reports 1 error: the `RESET` and `BOOT` outlines overlap slightly.

![PCB top](PCB/pcb_top.png)

## Hardware files

Everything is in [PCB/](PCB/):

| File | Use |
|---|---|
| `kicad/` | KiCad 10 project (schematic and PCB) |
| `Gerber_*.zip` | Board fabrication, 2 layers, 70 x 60 mm, with a 19.9 x 6.3 mm notch under the ESP32 antenna |
| `BOM_*.csv`, `CPL_*.csv` | Parts list (LCSC numbers) and placement file for assembly |
| `schematic.png` | Schematic |

Check part rotations in the manufacturer's assembly preview before ordering.

## Wiring

### Power

Feed 5 V into the `5V IN` screw terminal, or plug in USB-C. Diodes keep the two supplies apart, so both can be connected at once.

### Display

| Terminal | GC9A01 pin | ESP32-C6 |
|---|---|---|
| GND | GND | |
| 3V3 | VCC | |
| SCL | SCL | GPIO18 |
| SDA | SDA | GPIO19 |
| RES | RES | GPIO20 |
| DC | DC | GPIO21 |
| CS | CS | GPIO22 |
| BLK | BLK | GPIO23 |

Keep the cable short. If the picture shows noise, lower `TFT_SPI_HZ` in `include/config.h`.

### Load cells

The board takes four 3-wire half-bridge cells, one per terminal: `W` white, `R` red, `B` black. The PCB connects them into a full bridge.

Wire colours vary between suppliers, so check each cell with a multimeter. The two wires with the highest resistance between them go to `W` and `B`; the remaining one goes to `R`.

If the weight goes down when you add load, swap the red wires of `CELL 2` and `CELL 4`.

## Firmware

Build and flash over USB-C the first time, from PowerShell or cmd (this platform does not build from Git Bash):

```
pio run -e esp32-c6-usb -t upload
pio run -e esp32-c6-usb -t uploadfs
```

If the board is not detected, hold `BOOT`, press `RESET`, then release `BOOT`.

On first boot, join the `TapDisplay_AP` Wifi network to enter your Wifi details. The web UI is then at `http://BeerTapDisplay.local`. The serial console prints the password for updates over Wifi.

## Features

The screen, web UI, Home Assistant (MQTT) entities, demo mode, screenshots and updates over Wifi are the same as in the two-board Bluetooth version on `master`. Two things differ because of the hardware:

- There is no Bluetooth pairing, since the scale and display share one chip.
- The bare panel has no touch. To zero the scale by hand, hold `BOOT` for 2 seconds and let go, or use **Tare scale** in the web UI.

## Calibration

1. Put the empty keg on the scale and press **Tare scale** in the web UI. The zero is saved, so it survives a restart.
2. Add a known weight and note what the web UI shows.
3. In `include/config.h`, set `SCALE_CALIBRATION_FACTOR` to: current factor x displayed weight / real weight.
4. Flash again.

The default factor comes from the old hardware, so expect wrong weights until you do this.
