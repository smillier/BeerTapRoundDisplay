#include "config.h"
#include "display.h"
#include "weightmeasure.h"
#include <FS.h>
#include <SPIFFS.h>
#include <Arduino_GFX_Library.h>
#include "BmpClass.h"
#include <ESPAsyncWebServer.h>
#include <memory>
/* More data bus class: https://github.com/moononournation/Arduino_GFX/wiki/Data-Bus-Class */
/* ESP32-C3 only has one usable SPI peripheral for this (no HSPI/VSPI like the
 * classic ESP32), so spi_num is left out and the library picks the default. */
Arduino_DataBus *bus = new Arduino_ESP32SPI(TFT_DC, TFT_CS, TFT_SCK, TFT_MOSI, TFT_MISO);

/* More display class: https://github.com/moononournation/Arduino_GFX/wiki/Display-Class */
// Draws straight to the panel - a permanent RAM canvas here was tried for
// screenshots and reverted: 115KB held for the device's whole lifetime left
// too little heap for AsyncTCP, and the web server silently stopped
// accepting connections while everything else kept running. See
// sendDisplayScreenshot() for the on-demand alternative.
Arduino_GFX *gfx = new Arduino_GC9A01(bus, TFT_RST, 0 /* rotation */, true /* IPS */);
// `gfx` is only ever temporarily redirected (see sendDisplayScreenshot()) -
// this remembers the real panel so renderScreen()'s change-cache below is
// never updated from a throwaway render target.
static Arduino_GFX *const realPanel = gfx;

/*******************************************************************************
 * End of Arduino_GFX setting
 ******************************************************************************/

#include <WString.h>
#include <String.h>
#include "Preferences.h"
static BmpClass bmpClass;

static void updateMeter(int percent);
static void updateScaleStatus(int state);

// pixel drawing callback
static void bmpDrawCallback(int16_t x, int16_t y, uint16_t *bitmap, int16_t w, int16_t h)
{
  gfx->draw16bitRGBBitmap(x, y, bitmap, w, h);
}

// Prints text horizontally centred on screen at the given baseline y, in
// the given text size - the round bezel has no corners to anchor
// left-aligned text against, so every line is centred instead.
static void printCentered(const String &text, int16_t y, uint8_t size, uint16_t colour)
{
  gfx->setTextSize(size, size, 2);
  gfx->setTextColor(colour);
  int16_t x1, y1;
  uint16_t w, h;
  gfx->getTextBounds(text, 0, y, &x1, &y1, &w, &h);
  gfx->setCursor((gfx->width() - w) / 2, y);
  gfx->print(text);
}

// Remembers what was last drawn to the real panel, so refresh_display() can
// skip the fillScreen()+redraw (and the visible flicker that comes with it)
// when nothing on screen would actually change. Only meaningful for the
// real panel - sendDisplayScreenshot()'s throwaway canvas always needs a
// full draw since it starts blank each time.
static String lastBeerName;
static int lastIBU = -1, lastPercent = -1, lastScaleState = -1;
static float lastABV = -1.0f;
static String lastBeerFile;

// #########################################################################
//  Draws the whole screen (branding/beer info + gauge + status dot) against
//  whichever Arduino_GFX `gfx` currently points at - the real panel during
//  normal operation, or a throwaway canvas for sendDisplayScreenshot().
//  `force`: redraw even if nothing changed since the last call (needed for
//  the first draw, and for the screenshot canvas - see comment above).
// #########################################################################
void renderScreen(bool force)
{
  String beer_name = getBeerName();
  int beer_IBU = getBeerIBU();
  float beer_ABV = getBeerABV();
  String beer_File = getFileForEBC();

  float capacity = getBeerCapacity();
  int percent = (capacity > 0) ? constrain((int)(100 * getVolume() / capacity), 0, 100) : 0;
  int scaleState = !isScaleConnected() ? 0 : (isWeightStale() ? 1 : 2);

  // The screenshot canvas (gfx temporarily redirected) always draws fresh
  // and never touches the cache below - it starts blank every call and
  // isn't what the cache is tracking.
  bool isRealPanel = (gfx == realPanel);

  if (isRealPanel && !force && beer_name == lastBeerName && beer_IBU == lastIBU &&
      beer_ABV == lastABV && beer_File == lastBeerFile && percent == lastPercent &&
      scaleState == lastScaleState)
    return;

  if (isRealPanel)
  {
    lastBeerName = beer_name;
    lastIBU = beer_IBU;
    lastABV = beer_ABV;
    lastBeerFile = beer_File;
    lastPercent = percent;
    lastScaleState = scaleState;
  }

  gfx->fillScreen(BACKGROUND);

  File bmpFile = SPIFFS.open("/" + beer_File, "r");
  bmpClass.draw(
      &bmpFile, bmpDrawCallback, false /* useBigEndian */,
      0 /* x */, -50 /* y */, gfx->width() /* widthLimit */, gfx->height() /* heightLimit */);
  bmpFile.close();

  printCentered(beer_name, 115, 2, WHITE);
  printCentered("IBU " + String(beer_IBU) + " | ABV " + String(beer_ABV) + "%", 145, 1, DARKGREY);

  updateMeter(percent);
  updateScaleStatus(scaleState);
}

void display_init()
{
  gfx->begin();
  Serial.println("Display begin");

#ifdef TFT_BL
  pinMode(TFT_BL, OUTPUT);
  digitalWrite(TFT_BL, HIGH);
#endif

  renderScreen(true);
  Serial.println("End of display init");
}

void refresh_display()
{
  renderScreen(false);
}

// A throwaway Arduino_GFX target that only keeps ONE horizontal strip of the
// virtual 240x240 screen in RAM: writePixelPreclipped() drops anything
// outside [yOffset, yOffset+bufH). width()/height() still report the full
// screen size so renderScreen()'s own limits (BMP draw area, status-dot
// centring, etc.) are unaffected - only the backing storage is smaller.
class StripCapture : public Arduino_GFX
{
public:
  StripCapture(int16_t fullW, int16_t fullH, int16_t yOffset, int16_t bufH, uint16_t *buf)
      : Arduino_GFX(fullW, fullH), _yOffset(yOffset), _bufH(bufH), _buf(buf)
  {
    // The base constructor leaves _max_text_x/_max_text_y uninitialized -
    // normally setRotation() (called by real display drivers) sets them via
    // setTextBound(). Without this, text silently fails drawChar()'s bound
    // check and never renders.
    setTextBound(0, 0, fullW, fullH);
  }
  bool begin(int32_t speed = GFX_NOT_DEFINED) override { return true; }
  void writePixelPreclipped(int16_t x, int16_t y, uint16_t color) override
  {
    int16_t ly = y - _yOffset;
    if (x < 0 || x >= _width || ly < 0 || ly >= _bufH)
      return;
    _buf[(int32_t)ly * _width + x] = color;
  }

private:
  int16_t _yOffset, _bufH;
  uint16_t *_buf;
};

// #########################################################################
//  Streams one frame out as raw RGB565 bytes (X-Display-Width/Height
//  headers give the dimensions). Renders in a couple of horizontal strips
//  rather than one 240x240 buffer (115KB) - this device's heap gets
//  fragmented enough (WiFi+BLE+MQTT+AsyncTCP) that a single contiguous
//  block that large isn't reliably available (see GET /heap), even though
//  a permanent canvas isn't held anymore. Each strip is rendered and freed
//  in turn, so only one half-sized buffer is ever live at a time.
//  shortcut: redirects the shared `gfx` pointer for each strip's render
//  call, so a refresh_display() on another task during that brief window
//  could in theory draw to the wrong target - acceptable for this
//  manually-triggered diagnostic endpoint, not used by the web UI.
// #########################################################################
void sendDisplayScreenshot(AsyncWebServerRequest *request)
{
  const int16_t w = gfx->width();
  const int16_t fullH = gfx->height();
  const int16_t stripH = fullH / 2;
  const size_t stripBytes = (size_t)w * stripH * 2;
  const size_t totalLen = (size_t)w * fullH * 2;

  auto buf = std::shared_ptr<uint16_t>((uint16_t *)malloc(stripBytes), free);
  if (!buf)
  {
    request->send(500, "text/plain", "Screenshot buffer allocation failed (low heap)");
    return;
  }
  auto loadedStrip = std::make_shared<int>(-1);

  AsyncWebServerResponse *response = request->beginResponse(
      "application/octet-stream", totalLen,
      [w, fullH, stripH, stripBytes, totalLen, buf, loadedStrip](uint8_t *out, size_t maxLen, size_t index) -> size_t
      {
        int strip = index / stripBytes;
        if (strip != *loadedStrip)
        {
          StripCapture capture(w, fullH, strip * stripH, stripH, buf.get());
          Arduino_GFX *realGfx = gfx;
          gfx = &capture;
          renderScreen(true);
          gfx = realGfx;
          *loadedStrip = strip;
        }
        size_t offsetInStrip = index - (size_t)strip * stripBytes;
        size_t n = min(maxLen, stripBytes - offsetInStrip);
        n = min(n, totalLen - index);
        memcpy(out, ((uint8_t *)buf.get()) + offsetInStrip, n);
        return n;
      });
  response->addHeader("X-Display-Width", String(w));
  response->addHeader("X-Display-Height", String(fullH));
  request->send(response);
}

// Warm gradient for the gauge fill: a low-level red-amber ramping up to a
// full gold, so the direction (low = warning, full = good) reads
// intuitively, and it ties visually to the beer-icon palette.
static uint16_t gaugeColour(float t)
{
  t = constrain(t, 0.0f, 1.0f);
  uint16_t low = gfx->color565(200, 40, 20);
  uint16_t high = gfx->color565(255, 190, 60);
  uint8_t r = ((high >> 11) & 0x1F) * t + ((low >> 11) & 0x1F) * (1 - t);
  uint8_t g = ((high >> 5) & 0x3F) * t + ((low >> 5) & 0x3F) * (1 - t);
  uint8_t b = (high & 0x1F) * t + (low & 0x1F) * (1 - t);
  return (r << 11) | (g << 5) | b;
}

// #########################################################################
//  Draws the 300-degree ring gauge (fills the round bezel edge-to-edge)
//  for percent (0-100) of keg remaining, plus the percentage readout at
//  its centre - a chart with no visible scale needs the number too, not
//  just colour. Unfilled segments draw a dim grey track instead of bare
//  background, so the full range is always visible, not just what's left.
// #########################################################################
static void updateMeter(int percent)
{
  const int cx = gfx->width() / 2, cy = gfx->height() / 2 + 5;
  const int r = 120, w = r / 8;
  const int angle = 150; // half of the 300-degree sweep
  const int seg = 5, inc = 5;
  const uint16_t trackColour = gfx->color565(32, 32, 36);

  int v = map(percent, 0, 100, -angle, angle);

  for (int i = -angle; i < angle; i += inc)
  {
    float sx = cos((i - 90) * DEGTORAD), sy = sin((i - 90) * DEGTORAD);
    uint16_t x0 = sx * (r - w) + cx, y0 = sy * (r - w) + cy;
    uint16_t x1 = sx * r + cx, y1 = sy * r + cy;
    float sx2 = cos((i + seg - 90) * DEGTORAD), sy2 = sin((i + seg - 90) * DEGTORAD);
    int x2 = sx2 * (r - w) + cx, y2 = sy2 * (r - w) + cy;
    int x3 = sx2 * r + cx, y3 = sy2 * r + cy;

    uint16_t colour = (i < v) ? gaugeColour((float)(i + angle) / (angle * 2)) : trackColour;
    gfx->fillTriangle(x0, y0, x1, y1, x2, y2, colour);
    gfx->fillTriangle(x1, y1, x2, y2, x3, y3, colour);
  }

  printCentered(String(percent) + "%", 180, 3, WHITE);
}

// #########################################################################
//  Show a status dot indicating the BLE link state with the remote scale
//  (green = fresh data, yellow = connected but stale, red = disconnected)
//  in the 60-degree gap the ring gauge leaves at the bottom, so it never
//  overlaps the gauge itself.
// #########################################################################
static void updateScaleStatus(int state)
{
  int cx = gfx->width() / 2;
  int cy = gfx->height() / 2 + 5 + 95;
  int r = 6;

  // state: 0 = disconnected (red), 1 = connected but stale (yellow), 2 = fresh (green)
  uint16_t colour = (state == 0) ? RED : (state == 1) ? YELLOW
                                                        : GREEN;

  gfx->fillCircle(cx, cy, r, colour);
}
