# BeerTapRoundDisplay V2 - Remote Scale (ESP32-C6 + BLE)

![](https://github.com/smillier/BeerTapRoundDisplay/blob/master/doc/render1.png)

Fork of [BeerTapRoundDisplay](https://github.com/smillier/BeerTapRoundDisplay) that separates the scale (HX711 + weight sensors) from the round GC9A01 display. The two boards communicate over Bluetooth Low Energy instead of being wired together on a single ESP32.

![Two ESP32 boards - scale-esp32c6 and display-esp32 - talking over BLE](doc/architecture.svg)

`display-esp32` targets an all-in-one **ESP32-C3 + 1.28" round GC9A01 touch display** module (sold on AliExpress under the PCB reference "JCZN ESP32-2424S012"), instead of a bare ESP32 wired to a separate GC9A01 breakout. Long-pressing the screen sends a tare command, same as the "Tare" button in the web UI.

**Jump to:** [Why two boards](#why-two-boards) · [Repo structure](#repo-structure) · [BLE protocol](#ble-protocol) · [scale-esp32c6](#scale-esp32c6-hx711-wiring) · [display-esp32](#display-esp32-display) · [Web UI](#web-ui-beertap-control) · [Home Assistant](#home-assistant-mqtt) · [Security](#security) · [Flashing both boards](#flashing-both-boards) · [Limitations](#limitations--todo)

## Why two boards?

- The scale (HX711 + load cells) stays as close as possible to the keg, under its foot, far from the display, which is mounted remotely on the cabinet/fridge front panel.
- The ESP32-C6 is a natural fit for this node: small, cheap, native BLE, no need for Wifi/display/large flash on the scale side.
- The display keeps the existing Wifi/OTA/web server (beer config, IBU, ABV, SG...) and shows a status dot (green/orange/red) indicating how fresh the BLE link is.

## Repo structure

```
scale-esp32c6/     Scale firmware (HX711 -> BLE GATT server)
display-esp32/     Display firmware (BLE GATT client -> display + Wifi/webserver)
```

These are two independent PlatformIO projects, flashed separately (two `platformio.ini` files).

## BLE Protocol

The scale (`scale-esp32c6`) is the **BLE server (peripheral)**; the display (`display-esp32`) is the **BLE client (central)**. There's no BLE bonding/encryption (no sensitive data is exchanged) - instead the display connects by filtering on the service UUID, then **pins itself to that scale's BLE address** the first time it connects (saved via `setPairedScaleMac()`/`getPairedScaleMac()` in `config.cpp`). This keeps several scale/display pairs in the same room from cross-connecting: once paired, a display ignores every other scale advertising the same service UUID. "Reset pairing" in the web UI's Settings tab (`POST /reset_pairing`) forgets the saved address, e.g. after swapping to a different scale, so the next matching scale found is adopted as the new pairing.

| Element | UUID | Type | Content |
|---|---|---|---|
| Scale service | `a1f4e100-3b7a-4f56-9d1b-2f6a9c5e10a0` | - | - |
| Weight characteristic | `a1f4e101-3b7a-4f56-9d1b-2f6a9c5e11a0` | READ + NOTIFY | `float32` weight in grams |
| Command characteristic | `a1f4e102-3b7a-4f56-9d1b-2f6a9c5e12a0` | WRITE | `uint8`: `0x01` = tare |

These values are defined in `scale-esp32c6/include/config.h` and `display-esp32/include/config.h` (must stay identical on both sides).

Behavior:

- The scale measures weight every `WEIGHT_UPDATE_PERIOD_MS` (2s by default) and notifies the value if a client is connected.
- The display scans, connects to the first device advertising the service above, and automatically resubscribes on disconnection (`BLE_RECONNECT_PERIOD_MS`).
- Volume (weight / configured SG density on the display) is still computed on the display side, as before; the scale only reports raw weight.
- A "Tare" tap in the display's web UI (`POST /tare`) sends the command to the scale, which performs `scale.tare()`.
- `GET /scale_status` returns `{"connected":bool,"stale":bool}` for external monitoring.
- On the display, a dot at the top of the dial shows status: green = fresh data, orange = connected but stale data (> `BLE_WEIGHT_STALE_MS` = 15s), red = scale not connected.

## scale-esp32c6: HX711 wiring

| HX711 | ESP32-C6 |
|---|---|
| DOUT | GPIO2 |
| SCK | GPIO3 |
| VCC | 3.3V (or 5V depending on HX711 module) |
| GND | GND |

GPIO2/3 were chosen because GPIO4, 5, 8, 9, 15 are boot strapping pins on the ESP32-C6 and must be avoided. Adjust `SCALE_CALIBRATION_FACTOR` in `scale-esp32c6/include/config.h` for your own load cell (same calibration procedure as the original: weigh a known weight and adjust the factor).

### 4 load cells -> HX711 wiring

A keg platform typically sits on four corner load cells rather than one. They don't each need their own HX711: four 3- or 4-wire half-bridge load cells wire in parallel into the same full bridge (one HX711, same pins as above).

```mermaid
flowchart LR
    subgraph LC1["Load cell 1 (front-left)"]
        R1[Red]
        B1[Black]
        W1[White]
        G1[Green]
    end
    subgraph LC2["Load cell 2 (front-right)"]
        R2[Red]
        B2[Black]
        W2[White]
        G2[Green]
    end
    subgraph LC3["Load cell 3 (rear-left)"]
        R3[Red]
        B3[Black]
        W3[White]
        G3[Green]
    end
    subgraph LC4["Load cell 4 (rear-right)"]
        R4[Red]
        B4[Black]
        W4[White]
        G4[Green]
    end

    subgraph HX711["HX711"]
        EP["E+"]
        EM["E-"]
        AP["A+"]
        AM["A-"]
        DOUTH["DOUT"]
        SCKH["SCK"]
        VCCH["VCC"]
        GNDH["GND"]
    end

    R1 & R2 & R3 & R4 --> EP
    B1 & B2 & B3 & B4 --> EM
    W1 & W2 & W3 & W4 --> AP
    G1 & G2 & G3 & G4 --> AM

    subgraph ESP32C6["ESP32-C6"]
        GPIO2E["GPIO2"]
        GPIO3E["GPIO3"]
        V33E["3.3V"]
        GNDE["GND"]
    end

    DOUTH --> GPIO2E
    SCKH --> GPIO3E
    VCCH --> V33E
    GNDH --> GNDE
```

Wire colours (red = E+ excitation, black = E- excitation, white = A+ signal, green = A- signal) are the common convention for these load cells, but not universal: check your own load cell's datasheet before wiring.

`scale_setup()`/`scale_tare()`/`getWeight()` use `HX711::wait_ready_timeout()` (1s) instead of the library's plain `tare()`/`get_units()`, which otherwise block forever if the HX711 never pulls DOUT low (not wired yet, loose connection...). Without this guard, a disconnected load cell hangs `setup()` before BLE ever starts advertising; with it, the scale still comes up and reports `0.0`.

### Building scale-esp32c6 on Windows

This project uses the [pioarduino](https://github.com/pioarduino/platform-espressif32) platform fork (the official PlatformIO `espressif32` registry entry dropped Arduino framework support for ESP32-C6). Two Windows-specific gotchas:
- **Build from a native shell (cmd/PowerShell), not Git Bash/MSYS** - pioarduino's `idf_tools.py`/esptool install step explicitly refuses to run under MSYS ("MSys/Mingw is not supported").
- **Set the console to UTF-8 first** (`chcp 65001` in `cmd`/PowerShell, plus `$env:PYTHONIOENCODING="utf-8"`) - esptool's progress bar otherwise crashes PlatformIO's output relay under the default `cp1252` codepage.

## display-esp32: Display

Runs on an **ESP32-C3** all-in-one module with a built-in 1.28" round GC9A01 display and CST816 capacitive touch, everything on one small board/PCB (no separate breakout or wiring). Pins (see `display-esp32/include/config.h`):

| Function | Pin |
|---|---|
| TFT MOSI | GPIO7 |
| TFT SCLK | GPIO6 |
| TFT CS | GPIO10 |
| TFT DC | GPIO2 |
| TFT RST | not connected (module is reset over SPI) |
| TFT Backlight | GPIO3 |
| Touch SDA | GPIO4 |
| Touch SCL | GPIO5 |
| Touch RST | GPIO1 |
| Touch INT | GPIO0 |

The touch controller (CST816, I2C address `0x15`) is handled by `display-esp32/src/touch.cpp` using the [fbiego/CST816S](https://github.com/fbiego/CST816S) library: a **long-press** anywhere on the screen sends a tare command to the scale over BLE (a plain tap is deliberately ignored, so brushing the screen doesn't accidentally zero it).

The HX711 is no longer wired on this board (moved to `scale-esp32c6`).

The on-screen layout is centred for the round bezel, with a percentage
readout and a warm red-to-gold ring gauge (grey track for the unfilled
portion, colour-only gauges aren't accessible on their own) instead of the
original left-aligned text blocks:

| Keg low | Keg fuller |
|---|---|
| ![Display - low keg](doc/display-ui-empty.png) | ![Display - fuller keg](doc/display-ui-filled.png) |

### Web UI ("BeerTap Control")

`display-esp32/data/` (served over Wifi at the device's `http://<ip>/` or
`http://BeerTapDisplay.local/`) is a from-scratch dark/OLED-themed control panel,
implemented from a [Claude Design](https://claude.ai/design) mockup
("BeerTap Control", project `e4750120-6cf9-463d-8540-04c588b6e35e`) against the
device's real REST API: plain HTML/CSS/JS, no framework, no CDN dependency (system
fonts only, so it works with zero internet access, same as the rest of the device).
Replaces the previous jQuery + w3.css UI, which alone was ~330KB of the ~376KB
`data/` folder (mostly the bundled jQuery copy); the new UI is a fraction of that.

| Home | Settings |
|---|---|
| ![Home tab](doc/webui-home.png) | ![Settings tab](doc/webui-settings.png) |

- **Home tab**: live weight + circular level gauge (colour-coded green→red, same
  spirit as the physical display's own ring meter), Tare button, "full keg" capacity
  estimate (used only to compute the gauge %), and the beer profile form (name, SG,
  IBU, EBC, ABV)
- **Settings tab**: Wifi status + Reset Wifi, firmware/filesystem OTA upload (via
  ElegantOTA's real `/ota/start` + `/ota/upload` API, with a progress bar), and a
  Restart button
- New backend endpoints added to `setup.cpp` to support it:
  - `GET /beer_profile` - JSON `{name, sg, ibu, ebc, abv, capacity}`, single read to
    populate the form (existing per-field `POST` endpoints are unchanged, used for
    saving)
  - `POST /beer_capacity` - same pattern as the existing per-field beer endpoints;
    backed by a new `getBeerCapacity()`/`setBeerCapacity()` pair in `config.cpp`
    (`Preferences`, default `19.0`) - the capacity estimate persists on the device
    like every other beer field, rather than only in the browser
  - `POST /restart` - `ESP.restart()` after a short delay so the response reaches
    the client first
  - `POST /reset_wifi` - clears saved Wifi credentials
    (`WiFiManager::resetSettings()`, wrapped as `resetWifiSettings()` in
    `wifi_setup.cpp` to keep `WiFiManager.h` out of `setup.cpp` - see the comment on
    `connectWifi()` about the `HTTP_GET`/`HTTP_POST` enum collision with
    ESPAsyncWebServer) then reboots into the `TapDisplay_AP` portal
  - The old `/param.xml` + `/wparamxml` routes (a stale, unsynced static XML file)
    were removed, superseded by `/beer_profile`

### Home Assistant (MQTT)

`display-esp32` can publish to an MQTT broker with Home Assistant's
[MQTT discovery](https://www.home-assistant.io/integrations/mqtt/) format, so
it shows up as a device in HA with no YAML to write. Disabled by default -
configure it from the Settings tab (broker host, port, optional
username/password; empty host = disabled). Implementation lives in
`mqtt_ha.cpp`/`mqtt_ha.h`.

- Entities: a `weight` sensor (kg), a `scale_connected` binary sensor, read-only
  sensors for the beer profile (name, ABV, IBU, EBC, SG), and a `restart`
  button. No MQTT command for Tare or Wifi reset - those stay web-UI-only.
- Device identity is derived from the Wifi MAC (`beertap_<mac>`), so multiple
  displays on the same broker don't collide.
- States and the `online`/`offline` availability topic (set via MQTT's Last
  Will) are retained, so Home Assistant shows the last known values
  immediately after a restart instead of waiting for the next publish.
- `knolleary/PubSubClient`'s blocking calls are capped at a 2s socket timeout
  (`setSocketTimeout`) - this runs in the same single-threaded `loop()` as
  OTA and the display, so an unreachable broker can't stall either of those
  for PubSubClient's 15s default.

### Security

A penetration test of `display-esp32` found that every endpoint - including the web UI, the beer-profile API, `/tare`,
`/restart`, `/reset_wifi`, and most seriously the OTA firmware-upload path
(`/update`, `/ota/start`, `/ota/upload`) - had **no authentication of any kind**,
meaning anyone on the same network could silently reconfigure the device, reboot
it, wipe its Wifi settings, or push arbitrary firmware. This is now fixed:

- The two OTA channels (ElegantOTA's web upload *and* the separate `ArduinoOTA`
  WiFi-upload protocol on port 8266) are gated behind a single shared
  username/password (HTTP Basic auth - `checkAuth()` in `setup.cpp`, username
  fixed as `admin`), since arbitrary firmware upload is the most serious of the
  findings above. The regular web UI (`/`, `/tare`, beer-profile settings,
  `/restart`, `/reset_wifi`) is intentionally left open: this is a display on
  the owner's own LAN, and a login prompt there isn't worth the hassle.
- The password is **not** a hardcoded default shipped in every device running
  this firmware - `getApiPassword()` (`config.cpp`) generates a random 12-character
  password per device on first boot (ESP32 hardware RNG, ambiguous characters like
  `I`/`l`/`1`/`O`/`0` excluded since it's read off a Serial console), persists it
  via `Preferences`, and `initialize()` prints it to Serial **on every boot** so
  it can always be retrieved with just a USB cable.
- `POST /api_password` (requires the *current* password) also stays protected,
  and lets the owner set a memorable password for the OTA channels instead of
  living with the random one forever.
- First OTA flash after this version: open a Serial monitor at 115200 baud,
  power-cycle the device, and look for the `Web UI / OTA login` block printed
  right after boot. Use that username/password for ElegantOTA's `/update` page
  and for `pio run -t upload` over WiFi (`ArduinoOTA`).

## Flashing both boards

Each folder is a standalone PlatformIO project:

```bash
cd scale-esp32c6
pio run -t upload                     # ESP32-C6 over USB

cd ../display-esp32
pio run -e esp32-c3-usb -t upload     # ESP32-C3 firmware, first flash over USB
pio run -e esp32-c3-usb -t uploadfs   # ESP32-C3 filesystem image (data/ folder - web UI, beer BMPs)
pio run -e esp32-c3-ota -t upload     # subsequent firmware flashes over Wifi/OTA
                                       # (set upload_port in platformio.ini to the display's IP/hostname)
```

`display-esp32` keeps OTA (ArduinoOTA + ElegantOTA) as in the original project; `scale-esp32c6` is flashed over USB (no OTA, no Wifi on this board).

**The filesystem image (`uploadfs`) is required, not optional**: without it SPIFFS fails to mount, `initialize()` returns before ever calling `display_init()`, and the screen stays blank.

### Native-USB boards (JCZN ESP32-2424S012, ESP32-C6-DevKitM-1, clones): manual reset needed

Both boards talk USB through the chip's built-in USB-Serial/JTAG controller (no external CP210x/CH340 bridge), which has no reliable auto-reset circuit:
- **Entering bootloader mode** (before every `upload`/`uploadfs`): hold **BOOT**, tap **RESET** while still holding BOOT, then release BOOT.
- **Returning to normal run mode** (after every flash): a plain RESET tap is not reliable either - fully **unplug/replug the USB cable** to guarantee a clean boot into the app.
- **Opening a serial monitor can itself reset the board back into bootloader** (default DTR/RTS assertion on connect is misread as a reset request). If the monitor shows nothing at all right after a flash, reopen it with `pio device monitor -p COMx -b 115200 --rts 0 --dtr 0` before assuming the firmware is broken.

Hardware-verified on real boards (2026-07): `display-esp32` boots, connects to Wifi (falls back to the `TapDisplay_AP` WiFiManager captive portal if no credentials are saved), shows the beer dial, and long-press-to-tare over touch. `scale-esp32c6` advertises over BLE, the display connects (status dot green), and the tare command round-trips correctly (`Tare requested by display` logged on the scale on each long-press) - tested without load cells physically wired.

## Limitations / TODO

- The original single-board wired firmware, plus the `Case/` and `PCB/` files
  (3D enclosure, Eagle PCB) designed for that combined display+HX711 board,
  live on the [`wired-version`](../../tree/wired-version) branch: they were
  designed for one wired board, not this two-module BLE split, and a new
  enclosure/PCB for a wired variant is being designed there separately. This
  (`master`) branch is the active two-module BLE version going forward.
- Pairing is address-pinning, not BLE bonding/encryption (see [BLE Protocol](#ble-protocol)): fine for home use where only weight is transmitted, but worth keeping in mind if the protocol carries anything sensitive later. It also can't prevent a mix-up if two unpaired scale/display units both power on for the first time at the same moment in range of each other. Pair units one at a time.
