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

/*******************************************************************************
 * End of Arduino_GFX setting
 ******************************************************************************/

int keg_level = 0;
#include <WString.h>
#include <String.h>
#include "Preferences.h"
static BmpClass bmpClass;

// Meter colour schemes
#define RED2RED 0
#define GREEN2GREEN 1
#define BLUE2BLUE 2
#define BLUE2RED 3
#define GREEN2RED 4
#define RED2GREEN 5

// pixel drawing callback
static void bmpDrawCallback(int16_t x, int16_t y, uint16_t *bitmap, int16_t w, int16_t h)
{
  gfx->draw16bitRGBBitmap(x, y, bitmap, w, h);
}

// #########################################################################
//  Draws the whole screen (branding/beer info + gauge + status dot) against
//  whichever Arduino_GFX `gfx` currently points at - the real panel during
//  normal operation, or a throwaway canvas for sendDisplayScreenshot().
// #########################################################################
void renderScreen()
{
  gfx->fillScreen(BACKGROUND);

  String beer_name = getBeerName();
  String beer_IBU = (String)getBeerIBU();
  String beer_Sg = (String)getBeerSg();
  String beer_ABV = (String)getBeerABV();
  String beer_File = getFileForEBC();

  File bmpFile = SPIFFS.open("/" + beer_File, "r");
  gfx->setCursor(50, 190);
  bmpClass.draw(
      &bmpFile, bmpDrawCallback, false /* useBigEndian */,
      0 /* x */, -50 /* y */, gfx->width() /* widthLimit */, gfx->height() /* heightLimit */);
  bmpFile.close();

  gfx->setTextSize(2 /* x scale */, 2 /* y scale */, 2);
  gfx->setTextColor(WHITE);
  gfx->setCursor(50, 120);
  gfx->println(beer_name);
  gfx->setCursor(70, 150);
  gfx->println("IBU: " + beer_IBU);
  gfx->setCursor(70, 170);
  gfx->println("ABV: " + beer_ABV);

  updateMeter();
  updateScaleStatus();
}

void display_init()
{
  gfx->begin();
  Serial.println("Display begin");

#ifdef TFT_BL
  pinMode(TFT_BL, OUTPUT);
  digitalWrite(TFT_BL, HIGH);
#endif

  renderScreen();
  Serial.println("End of display init");
}

void refresh_display()
{
  renderScreen();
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
          renderScreen();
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

// #########################################################################
// Return a 16 bit rainbow colour
// #########################################################################
unsigned int rainbow(uint8_t value)
{
  // Value is expected to be in range 0-127
  // The value is converted to a spectrum colour from 0 = blue through to 127 = red

  uint8_t red = 0; // Red is the top 5 bits of a 16 bit colour value
  uint8_t g = 0;// Green is the middle 6 bits
  uint8_t b = 0; // Blue is the bottom 5 bits

  uint8_t quadrant = value / 32;

  if (quadrant == 0) {
    b = 31;
    g = 2 * (value % 32);
    red = 0;
  }
  if (quadrant == 1) {
    b = 31 - (value % 32);
    g = 63;
    red = 0;
  }
  if (quadrant == 2) {
    b = 0;
    g = 63;
    red = value % 32;
  }
  if (quadrant == 3) {
    b = 0;
    g = 63 - 2 * (value % 32);
    red = 31;
  }
  return (red << 11) + (g << 5) + b;
}



void clearDynamicZones()
{
    //gfx->fillRect(50,190,230,20,BLACK);
    //clearMeter(100)
}



void updateMeter()
{
     float volume = getVolume();
    int valueToPrint = (100/19) * volume;
    // Set the the position, gap between meters, and inner radius of the meters
    int xpos = 0, ypos = 5, gap = 4, radius = 120;

    // Draw meter and get back x position of next meter
    xpos = gap + ringMeter(valueToPrint, 0, 100, xpos, ypos, radius, "L", RED2GREEN); // Draw analogue meter
}

// #########################################################################
//  Show a small dot at the top of the screen indicating the BLE link state
//  with the remote scale: green = fresh data, orange = connected but stale,
//  red = disconnected.
// #########################################################################
void updateScaleStatus()
{
  int cx = gfx->width() / 2;
  int cy = 14;
  int r = 6;

  uint16_t colour;
  if (!isScaleConnected())
    colour = RED;
  else if (isWeightStale())
    colour = YELLOW;
  else
    colour = GREEN;

  gfx->fillCircle(cx, cy, r, BACKGROUND); // clear previous dot
  gfx->fillCircle(cx, cy, r, colour);
}

// #########################################################################
//  Draw the meter on the screen, returns x coord of righthand side
// #########################################################################
int ringMeter(int value, int vmin, int vmax, int x, int y, int r, char *units, uint8_t scheme)
{
  // Minimum value of r is about 52 before value text intrudes on ring
  // drawing the text first is an option

  x += r; y += r;   // Calculate coords of centre of ring

  int w = r / 8;    // Width of outer ring is 1/4 of radius

  int angle = 150;  // Half the sweep angle of meter (300 degrees)

  int text_colour = 5; // To hold the text colour

  int v = map(value, vmin, vmax, -angle, angle); // Map the value to an angle v

  byte seg = 5; // Segments are 5 degrees wide = 60 segments for 300 degrees
  byte inc = 5; // Draw segments every 5 degrees, increase to 10 for segmented ring

  // Draw colour blocks every inc degrees
  for (int i = -angle; i < angle; i += inc) {

    // Choose colour from scheme
    int colour = 0;
    switch (scheme) {
      case 0: colour = 1; break; // Fixed colour
      case 1: colour = 2; break; // Fixed colour
      case 2: colour = 3; break; // Fixed colour
      case 3: colour = rainbow(map(i, -angle, angle, 0, 127)); break; // Full spectrum blue to red
      case 4: colour = rainbow(map(i, -angle, angle, 63, 127)); break; // Green to red (high temperature etc)
      case 5: colour = rainbow(map(i, -angle, angle, 127, 63)); break; // Red to green (low battery etc)
      default: colour = 2; break; // Fixed colour
    }

    // Calculate pair of coordinates for segment start
    float sx = cos((i - 90) * 0.0174532925);
    float sy = sin((i - 90) * 0.0174532925);
    uint16_t x0 = sx * (r - w) + x;
    uint16_t y0 = sy * (r - w) + y;
    uint16_t x1 = sx * r + x;
    uint16_t y1 = sy * r + y;

    // Calculate pair of coordinates for segment end
    float sx2 = cos((i + seg - 90) * 0.0174532925);
    float sy2 = sin((i + seg - 90) * 0.0174532925);
    int x2 = sx2 * (r - w) + x;
    int y2 = sy2 * (r - w) + y;
    int x3 = sx2 * r + x;
    int y3 = sy2 * r + y;

    if (i < v) { // Fill in coloured segments with 2 triangles
      gfx->fillTriangle(x0, y0, x1, y1, x2, y2, colour);
      gfx->fillTriangle(x1, y1, x2, y2, x3, y3, colour);
      text_colour = colour; // Save the last colour drawn
    }
    else // Fill in blank segments
    {
      gfx->fillTriangle(x0, y0, x1, y1, x2, y2, 0);
      gfx->fillTriangle(x1, y1, x2, y2, x3, y3, 0);
    }
  }

  return x + r; // x coord of righthand side of the ring
}
