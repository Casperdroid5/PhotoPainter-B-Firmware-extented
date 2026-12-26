/*****************************************************************************
* | File      	:   GUI_BMPfile.h
* | Author      :   Waveshare team
* | Function    :   Hardware underlying interface
* | Info        :
*                   Used to shield the underlying layers of each master
*                   and enhance portability
*----------------
* |	This version:   V1.0
* | Date        :   2022-10-11
* | Info        :   
* -----------------------------------------------------------------------------
#
# Permission is hereby granted, free of charge, to any person obtaining a copy
# of this software and associated documnetation files (the "Software"), to deal
# in the Software without restriction, including without limitation the rights
# to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
# copies of the Software, and to permit persons to  whom the Software is
# furished to do so, subject to the following conditions:
#
# The above copyright notice and this permission notice shall be included in
# all copies or substantial portions of the Software.
#
# THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
# IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
# FITNESS OR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
# AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
# LIABILITY WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
# OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
# THE SOFTWARE.
#
******************************************************************************/
#include "GUI_BMPfile.h"
#include "GUI_RenderControl.h"
#include "GUI_Paint.h"
#include "GUI_ImageTarget.h"
#include "GUI_Resize.h"
#include "DEV_Config.h"
#include "Debug.h"

#include <stdlib.h>	//exit()
#include <string.h> //memset()
#include <math.h> //memset()

#include "f_util.h"
#include "ff.h"

static uint8_t bmp_ink(const uint8_t *p){
    // BGR, all prepared WaveShare colors match exactly. For malformed/non-
    // palette pixels choose nearest ideal ink (no re-dithering).
    static const uint8_t colors[6][3]={{0,0,0},{255,255,255},{0,255,255},{0,0,255},{255,0,0},{0,255,0}};
    static const uint8_t codes[6]={0,1,2,3,5,6};
    unsigned best=0;int dist=0x7fffffff;
    for(unsigned k=0;k<6;k++){
        int b=p[0]-colors[k][0],g=p[1]-colors[k][1],r=p[2]-colors[k][2];
        int d=b*b+g*g+r*r;if(d<dist){dist=d;best=k;}if(!d)break;
    }
    return codes[best];
}
static UBYTE bmp_region(FIL *f,const BMPFILEHEADER *fh,const BMPINFOHEADER *ih){
    uint32_t sw=ih->biWidth,sh=ih->biHeight;
    uint16_t tw,th;GUI_ImageTargetPrepare(sw,sh,1,&tw,&th);
    uint32_t stride=(sw*3+3)&~3u;
    if(ih->biCompression||ih->biPlanes!=1||fh->bOffset<54||
       (uint64_t)fh->bOffset+(uint64_t)stride*sh>f_size(f))return 1;
    uint8_t *row=malloc(stride);if(!row)return 1;
    bool fit=GUI_ResizeIsFit();
    uint32_t rw,rh;
    if((uint64_t)tw*sh>=(uint64_t)th*sw ? !fit : fit){rw=tw;rh=sh*tw/sw;}
    else{rh=th;rw=sw*th/sh;}
    if(!rw)rw=1;if(!rh)rh=1;
    uint32_t cropx=fit?0:(rw-tw+1)/2,cropy=fit?0:(rh-th+1)/2;
    uint32_t left=fit?(tw-rw)/2:0,top=fit?(th-rh)/2:0;
    uint32_t content_w=fit?rw:tw,content_h=fit?rh:th;
    uint8_t border=GUI_ResizeBlackBorder()?0:1;
    uint32_t previous=UINT32_MAX;
    uint64_t start=time_us_64();UBYTE ret=0;
    for(uint32_t y=0;y<th;y++){
        watchdog_update();
        if(!GUI_RenderContinue()||time_us_64()-start>60000000ull){ret=1;break;}
        bool within=y>=top&&y<top+content_h;
        if(within){
            uint32_t sy=((2*(cropy+y-top)+1)*sh)/(2*rh);
            if(sy>=sh)sy=sh-1;
            if(sy!=previous){
                UINT got=0;
                if(f_lseek(f,fh->bOffset+(sh-1-sy)*stride)!=FR_OK||
                    f_read(f,row,stride,&got)!=FR_OK||got!=stride){ret=1;break;}
                previous=sy;
            }
        }
        for(uint32_t x=0;x<tw;x++){
            uint8_t color=border;
            if(within&&x>=left&&x<left+content_w){
                uint32_t sx=((2*(cropx+x-left)+1)*sw)/(2*rw);
                if(sx>=sw)sx=sw-1;
                color=bmp_ink(row+3*sx);
            }
            GUI_ImageTargetPaintPixel(tw-1-x,th-1-y,color);
        }
    }
    free(row);return ret;
}

UBYTE GUI_ReadBmp_RGB_6Color(const char *path, UWORD Xstart, UWORD Ystart)
{
    BMPFILEHEADER bmpFileHeader;  //Define a bmp file header structure
    BMPINFOHEADER bmpInfoHeader;  //Define a bmp info header structure
    
    FRESULT fr;
    FIL fil;
    UINT br;
    printf("open %s", path);
    fr = f_open(&fil, path, FA_READ);
    if (FR_OK != fr) {
        printf("f_open(%s) error: %s (%d)\n", path, FRESULT_str(fr), fr);
        return 1;
    }
    
    // Set the file pointer from the beginning
    f_lseek(&fil, 0);
    f_read(&fil, &bmpFileHeader, sizeof(BMPFILEHEADER), &br);   // sizeof(BMPFILEHEADER) must be 14
    if (br != sizeof(BMPFILEHEADER)) {
        printf("f_read bmpFileHeader error\r\n");
        f_close(&fil);
        return 1;
    }
    f_read(&fil, &bmpInfoHeader, sizeof(BMPINFOHEADER), &br);   // sizeof(BMPFILEHEADER) must be 50
    if (br != sizeof(BMPINFOHEADER)) {
        printf("f_read bmpInfoHeader error\r\n");
        f_close(&fil);
        return 1;
    }
    // Only 800x480 / 480x800 24-bit BMPs (as made by convert.py) are supported.
    // Anything else (e.g. a JPG sent here by mistake) would make the loops
    // below run for ages on garbage sizes and trip the watchdog.
    if(bmpFileHeader.bType != 0x4D42 || bmpInfoHeader.biBitCount != 24 ||
       bmpInfoHeader.biWidth == 0 || bmpInfoHeader.biWidth > 800 ||
       bmpInfoHeader.biHeight == 0 || bmpInfoHeader.biHeight > 800) {
        printf("not a supported BMP: type 0x%04x, %lu x %lu, %u bit\r\n", bmpFileHeader.bType,
               (unsigned long)bmpInfoHeader.biWidth, (unsigned long)bmpInfoHeader.biHeight, bmpInfoHeader.biBitCount);
        f_close(&fil);
        return 1;
    }

    if(GUI_ImageTargetIsRegion()){
        UBYTE ret=bmp_region(&fil,&bmpFileHeader,&bmpInfoHeader);
        f_close(&fil);return ret;
    }

    if(bmpInfoHeader.biWidth > bmpInfoHeader.biHeight)
        Paint_SetRotate(0);
    else
        Paint_SetRotate(90);

    printf("pixel = %d * %d\r\n", bmpInfoHeader.biWidth, bmpInfoHeader.biHeight);

    // Determine if it is a monochrome bitmap
    int readbyte = bmpInfoHeader.biBitCount;
    if(readbyte != 24){
        printf("Bmp image is not 24 bitmap!\n");
    }
    // Read image data into the cache
    UWORD x, y;
    UBYTE Rdata[3];
    
    f_lseek(&fil, bmpFileHeader.bOffset);

    UBYTE color = 1;
    printf("read data\n");
    
    for(y = 0; y < bmpInfoHeader.biHeight; y++) {//Total display column
        if(!GUI_RenderContinue()){f_close(&fil);return 1;}
        for(x = 0; x < bmpInfoHeader.biWidth ; x++) {//Show a line in the line
            if(f_read(&fil, (char *)Rdata, 1, &br) != FR_OK || br != 1) {
                perror("get bmpdata:\r\n");
                f_close(&fil);
                return 1;
            }
            if(f_read(&fil, (char *)Rdata+1, 1, &br) != FR_OK || br != 1) {
                perror("get bmpdata:\r\n");
                f_close(&fil);
                return 1;
            }
            if(f_read(&fil, (char *)Rdata+2, 1, &br) != FR_OK || br != 1) {
                perror("get bmpdata:\r\n");
                f_close(&fil);
                return 1;
            }

			if(Rdata[0] == 0 && Rdata[1] == 0 && Rdata[2] == 0){
				// Image[x+(y* bmpInfoHeader.biWidth )] =  0;//Black
                color = 0;
			}else if(Rdata[0] == 255 && Rdata[1] == 255 && Rdata[2] == 255){
				// Image[x+(y* bmpInfoHeader.biWidth )] =  1;//White
                color = 1;
			}else if(Rdata[0] == 0 && Rdata[1] == 255 && Rdata[2] == 255){
				// Image[x+(y* bmpInfoHeader.biWidth )] =  2;//Yellow
                color = 2;
			}else if(Rdata[0] == 0 && Rdata[1] == 0 && Rdata[2] == 255){
				// Image[x+(y* bmpInfoHeader.biWidth )] =  3;//Red
                color = 3;
			}else if(Rdata[0] == 255 && Rdata[1] == 0 && Rdata[2] == 0){
				// Image[x+(y* bmpInfoHeader.biWidth )] =  5;//Blue
                color = 5;
			}else if(Rdata[0] == 0 && Rdata[1] == 255 && Rdata[2] == 0){
				// Image[x+(y* bmpInfoHeader.biWidth )] =  6;//Green
                color = 6;
			}
            Paint_SetPixel(Xstart + bmpInfoHeader.biWidth-1-x, Ystart + y, color);
        }
        watchdog_update();
    }
    printf("close file\n");
    f_close(&fil);

    return 0;
}


