/*******************************************************************************
 * BMP Class
 * 
 * Rewrite from: https://github.com/Jaycar-Electronics/Arduino-Picture-Frame.git
 ******************************************************************************/
#ifndef _BMPCLASS_H_
#define _BMPCLASS_H_

/* Wio Terminal */
#if defined(ARDUINO_ARCH_SAMD) && defined(SEEED_GROVE_UI_WIRELESS)
#include <Seeed_FS.h>
#elif defined(ESP32) || defined(ESP8266)
#include <FS.h>
#else
#include <SD.h>
#endif

typedef void(BMP_DRAW_CALLBACK)(int16_t x, int16_t y, uint16_t *bitmap, int16_t w, int16_t h);

class BmpClass
{
public:
    void draw(
        File *f, BMP_DRAW_CALLBACK *bmpDrawCallback,
        int16_t x, int16_t y, int16_t widthLimit, int16_t heightLimit)
    {
        _bmpDrawCallback = bmpDrawCallback;
        _heightLimit = heightLimit;

        int16_t u, v;
        uint32_t xend;

        getbmpparms(f);

        //validate bitmap
        if ((bmtype == 19778) && (bmwidth > 0) && (bmheight > 0) && (bmbpp == 24 || bmbpp == 32))
        {
            //centre image
            u = (widthLimit - bmwidth) / 2;
            v = (heightLimit - bmheight) / 2;
            u = (u < 0) ? x : x + u;
            v = (v < 0) ? y : y + v;
            xend = (bmwidth > widthLimit) ? widthLimit : bmwidth;

            bmpRow = (uint16_t *)malloc(xend * 2);
            if (!bmpRow)
            {
                Serial.println(F("bmpRow malloc failed."));
                return;
            }
            drawbmtrue(f, u, v, xend);
            free(bmpRow);
        }
    }

private:
    // draw true colour bitmap at (u,v), 24 or 32 bits per pixel only
    void drawbmtrue(File *f, int16_t u, int16_t v, uint32_t xend)
    {
        int16_t i, ystart;
        uint32_t x, y;
        byte r, g, b;
        bmbpl = ((bmbpp * bmwidth + 31) / 32) * 4; //bytes per line, due to 32bit chunks
        ystart = 0;
        if (bmheight > _heightLimit)
        {
            ystart = bmheight - _heightLimit; //don't draw if it's outside screen
        }
        for (y = ystart; y < bmheight; y++)
        {                                   //invert in calculation (y=0 is bottom)
            f->seek(bmdataptr + y * bmbpl); //seek at start of line
            for (x = 0; x < xend; x++)
            {
                b = f->read();
                g = f->read();
                r = f->read();
                if (bmbpp == 32)
                {
                    f->read(); //dummy byte for 32bit
                }
                bmpRow[x] = ((r & 0xf8) << 8) | ((g & 0xfc) << 3) | (b >> 3);
            }
            _bmpDrawCallback(u, v + bmheight - 1 - y, bmpRow, xend, 1);
        }
    }

    void getbmpparms(File *f)
    {               //load into globals as ints-some parameters are 32 bit, but we can't handle this size anyway
        byte h[48]; //header is 54 bytes typically, but we don't need it all
        int16_t i;
        f->seek(0); //set start of file
        for (i = 0; i < 48; i++)
        {
            h[i] = f->read(); //read header
        }
        bmtype = h[0] + (h[1] << 8);      //offset 0 'BM'
        bmdataptr = h[10] + (h[11] << 8); //offset 0xA pointer to image data
        bmhdrsize = h[14] + (h[15] << 8); //dib header size (0x28 is usual)
        //files may vary here, if !=28, unsupported type, put default values
        bmwidth = 0;
        bmheight = 0;
        bmbpp = 0;
        if ((bmhdrsize == 0x28) || (bmhdrsize == 0x38))
        {
            bmwidth = h[18] + (h[19] << 8);   //width
            bmheight = h[22] + (h[23] << 8);  //height
            bmbpp = h[28] + (h[29] << 8);     //bits per pixel
        }
        // Serial.printf("bmtype: %d, bmhdrsize: %d, bmwidth: %d, bmheight: %d, bmbpp: %d\n", bmtype, bmhdrsize, bmwidth, bmheight, bmbpp);
    }

    BMP_DRAW_CALLBACK *_bmpDrawCallback;
    int16_t _heightLimit;

    uint16_t bmtype, bmdataptr;                              //from header
    uint32_t bmhdrsize, bmwidth, bmheight, bmbpp;            //from DIB Header
    uint16_t bmbpl;                                          //bytes per line- derived
    uint16_t *bmpRow;
};

#endif // _BMPCLASS_H_
