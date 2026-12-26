/*****************************************************************************
* | File      	:   GUI_JPGfile.c
* | Function    :   Decode a JPEG from the SD card straight into the 6-color
*                   frame buffer.
*
*   Pipeline (streamed, the full RGB image never sits in RAM):
*     SD --f_read--> TJpgDec (MCU blocks, optional 1/2..1/8 descale)
*        --> strip buffer (one MCU row) --> streamed bicubic resample +
*        center crop --> ink-vivid colour conversion
*        --> Paint_SetPixel()
*
*   RAM: ~16 KB decoder work area + strip (srcW * MCU height * 3, <= ~77 KB)
*        + 2 error rows (~10 KB), on top of the 192 KB frame buffer.
******************************************************************************/
#include "GUI_JPGfile.h"
#include "GUI_RenderControl.h"
#include "GUI_Paint.h"
#include "GUI_Dither.h"
#include "GUI_Resize.h"
#include "GUI_ImageProbe.h"
#include "GUI_ImageTarget.h"
#include "tjpgd.h"

#include "ff.h"
#include "f_util.h"
#include "pico/stdlib.h"
#include "hardware/watchdog.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define JPG_BUDGET_US 60000000ull
#define JPG_MAX_FILE (64u * 1024u * 1024u)
#define JPG_MAX_PIXELS (24u * 1024u * 1024u)
#define JPG_WORK_SIZE   16384   /* TJpgDec needs ~11 KB with JD_SZBUF 2048 + JD_FASTDECODE 2 */

typedef struct {
    FIL fil;
    uint64_t start_us;
    bool expired;
    uint16_t sw, sh;        /* decoded (descaled) source size */
    uint16_t tw, th;        /* target size: 800x480 or 480x800 */
    uint32_t num, den;      /* source pixels per target pixel = num / den */
    uint32_t x0, y0;        /* center-crop offset, in source pixels */
    uint16_t *sx_lut;       /* target x -> source x */
    uint8_t *strip;         /* one MCU row of decoded RGB888 */
    uint16_t next_oy;       /* next target row to produce */
    int16_t *err_cur;       /* error row, padded on each edge */
    int16_t *err_next;
    GUI_Resize *resize;
    uint8_t *row_rgb;       /* resampled target row */
    uint64_t t_read_us;     /* time spent in f_read */
    uint64_t t_dither_us;   /* time spent resampling + dithering */
} jpg_ctx_t;

static size_t jpg_in(JDEC *jd, uint8_t *buf, size_t n)
{
    jpg_ctx_t *c = (jpg_ctx_t *)jd->device;
    if (!GUI_RenderContinue()) return 0;
    if (time_us_64() - c->start_us >= JPG_BUDGET_US) {
        c->expired = true;
        return 0;
    }
    watchdog_update();
    if (buf) {
        uint64_t t0 = time_us_64();
        UINT br = 0;
        FRESULT fr = f_read(&c->fil, buf, n, &br);
        c->t_read_us += time_us_64() - t0;
        return (fr == FR_OK) ? br : 0;
    }
    return (f_lseek(&c->fil, f_tell(&c->fil) + n) == FR_OK) ? n : 0;
}

static void dither_row(jpg_ctx_t *c, uint16_t oy, const uint8_t *rgb)
{
    GUI_DitherRow(c->tw, c->th, oy, rgb, c->err_cur, c->err_next);
    int16_t *tmp = c->err_cur;
    c->err_cur = c->err_next;
    c->err_next = tmp;
}

static bool jpg_resize_tick(void *user) {
    jpg_ctx_t *c=user;
    watchdog_update();
    if(!GUI_RenderContinue())return false;
    if(time_us_64()-c->start_us>=JPG_BUDGET_US){c->expired=true;return false;}
    return true;
}
static bool jpg_resize_row(void *user, uint16_t y, const uint8_t *rgb)
{
    jpg_ctx_t *c=user;
    if (!GUI_RenderContinue() || y!=c->next_oy) return false;
    dither_row(c,y,rgb);
    DEV_SetStage(STAGE_JPG_DECODE,++c->next_oy);
    watchdog_update();
    if (time_us_64()-c->start_us>=JPG_BUDGET_US) {
        c->expired=true;
        return false;
    }
    return true;
}

static int jpg_out(JDEC *jd, void *bitmap, JRECT *rect)
{
    jpg_ctx_t *c = (jpg_ctx_t *)jd->device;
    if (!GUI_RenderContinue()) return 0;
    if (time_us_64() - c->start_us >= JPG_BUDGET_US) {
        c->expired = true;
        return 0;
    }
    watchdog_update();
    uint16_t bw = rect->right - rect->left + 1;
    uint16_t bh = rect->bottom - rect->top + 1;
    const uint8_t *src = (const uint8_t *)bitmap;

    /* All blocks of one MCU row share rect->top, so the strip is indexed from it */
    for (uint16_t r = 0; r < bh; r++) {
        memcpy(c->strip + ((uint32_t)r * c->sw + rect->left) * 3, src + (uint32_t)r * bw * 3, bw * 3);
    }

    if (rect->right != c->sw - 1) {
        return 1;   /* MCU row not complete yet */
    }

    /* MCU row complete: emit every target row whose source row lies in it */
    uint64_t t0 = time_us_64();
    if(c->resize){
        for(uint32_t y=rect->top;y<=rect->bottom;y++){
            if(!GUI_ResizePush(c->resize,y,c->strip+(y-rect->top)*(uint32_t)c->sw*3))return 0;
            watchdog_update();
            if(!GUI_RenderContinue())return 0;
            if(time_us_64()-c->start_us>=JPG_BUDGET_US){c->expired=true;return 0;}
        }
        c->t_dither_us += time_us_64()-t0;
        return 1;
    }
    uint32_t bottom = rect->bottom + 1;
    while (c->next_oy < c->th) {
        uint32_t sy = c->y0 + (uint32_t)c->next_oy * c->num / c->den;
        if (sy >= c->sh) sy = c->sh - 1;
        if (sy >= bottom) break;
        if (sy < rect->top) sy = rect->top;     /* cannot happen with monotonic mapping, be safe */

        const uint8_t *srow = c->strip + (sy - rect->top) * c->sw * 3;
        uint8_t *d = c->row_rgb;
        for (uint16_t x = 0; x < c->tw; x++, d += 3) {
            const uint8_t *s = srow + c->sx_lut[x] * 3;
            d[0] = s[0];
            d[1] = s[1];
            d[2] = s[2];
        }
        dither_row(c, c->next_oy,c->row_rgb);
        c->next_oy++;
        DEV_SetStage(STAGE_JPG_DECODE, c->next_oy);
        if (!GUI_RenderContinue()) return 0;
        if (time_us_64() - c->start_us >= JPG_BUDGET_US) {
            c->expired = true;
            return 0;
        }
    }
    c->t_dither_us += time_us_64() - t0;

    watchdog_update();
    return 1;
}

const char *GUI_JpgErrorStr(int err)
{
    switch (err) {
    case JDR_OK:        return "OK";
    case JDR_INTR:      return "interrupted";
    case JDR_INP:       return "read error / truncated file";
    case JDR_MEM1:      return "decoder work area too small";
    case JDR_MEM2:      return "input buffer too small";
    case JDR_PAR:       return "parameter error";
    case JDR_FMT1:      return "broken JPEG data";
    case JDR_FMT2:      return "unsupported JPEG variant";
    case JDR_FMT3:      return "unsupported JPEG (progressive?)";
    case JPG_ERR_OPEN:  return "cannot open file";
    case JPG_ERR_NOMEM: return "out of memory";
    case JPG_ERR_LIMIT: return "JPEG exceeds size limit";
    case JPG_ERR_TIMEOUT: return "JPEG time budget exceeded";
    default:            return "unknown error";
    }
}

int GUI_ReadJpg_RGB_6Color(const char *path)
{
    uint64_t t_start = time_us_64();
    int ret = 0;
    void *work = NULL;
    jpg_ctx_t *c = calloc(1, sizeof(jpg_ctx_t));
    if (!c) return JPG_ERR_NOMEM;
    c->start_us = t_start;

    printf("[JPG] open %s\r\n", path);
    FRESULT fr = f_open(&c->fil, path, FA_READ);
    if (fr != FR_OK) {
        printf("[JPG] f_open error: %s (%d)\r\n", FRESULT_str(fr), fr);
        free(c);
        return JPG_ERR_OPEN;
    }
    uint32_t fsize = (uint32_t)f_size(&c->fil);

    if (fsize > JPG_MAX_FILE) { ret = JPG_ERR_LIMIT; goto done; }
    GUI_ImageInfo info={0,0,1};
    // Orientation is metadata only; TJpgDec still performs the actual decode.
    if(!GUI_ProbeJpeg(&c->fil,&info))info.orientation=1;
    if(f_lseek(&c->fil,0)!=FR_OK){ret=JPG_ERR_OPEN;goto done;}
    work = malloc(JPG_WORK_SIZE);
    if (!work) { ret = JPG_ERR_NOMEM; goto done; }

    JDEC jd;
    DEV_SetStage(STAGE_JPG_DECODE, 0);
    JRESULT jr = jd_prepare(&jd, jpg_in, work, JPG_WORK_SIZE, c);
    uint64_t t_prepared = time_us_64();
    c->t_read_us = 0;   /* header reads are counted in "open+header" */
    if (jr != JDR_OK) {
        printf("[JPG] jd_prepare error %d: %s\r\n", jr, GUI_JpgErrorStr(jr));
        ret = jr;
        goto done;
    }

    if (!jd.width || !jd.height || (uint32_t)jd.width * jd.height > JPG_MAX_PIXELS) {
        ret = JPG_ERR_LIMIT; goto done;
    }
    GUI_ImageTargetPrepare(jd.width,jd.height,info.orientation,&c->tw,&c->th);
    printf("[JPG] EXIF orientation %u\r\n",info.orientation);

    /* Largest TJpgDec descale that still covers the target (only downscale) */
    uint8_t scale = 0;
    while (scale < 3 && (jd.width >> (scale + 1)) >= c->tw && (jd.height >> (scale + 1)) >= c->th) {
        scale++;
    }
    c->sw = jd.width >> scale;
    c->sh = jd.height >> scale;

    /* Cover + center crop (convert.py default "scale" mode does the same) */
    if ((uint32_t)c->tw * c->sh >= (uint32_t)c->th * c->sw) {   /* source taller: width decides */
        c->num = c->sw; c->den = c->tw;
        uint32_t vh = (uint32_t)c->th * c->sw / c->tw;
        c->x0 = 0;
        c->y0 = (c->sh > vh) ? (c->sh - vh) / 2 : 0;
    } else {                                                    /* source wider: height decides */
        c->num = c->sh; c->den = c->th;
        uint32_t vw = (uint32_t)c->tw * c->sh / c->th;
        c->y0 = 0;
        c->x0 = (c->sw > vw) ? (c->sw - vw) / 2 : 0;
    }

    uint16_t strip_h = (uint16_t)(jd.msy * 8) >> scale;
    if (strip_h == 0) strip_h = 1;
    c->strip    = malloc((size_t)c->sw * strip_h * 3);
    c->sx_lut   = malloc(c->tw * sizeof(uint16_t));
    c->row_rgb  = malloc(c->tw * 3);
    c->err_cur  = calloc((c->tw + GUI_DITHER_ROW_PAD) * 3, sizeof(int16_t));
    c->err_next = calloc((c->tw + GUI_DITHER_ROW_PAD) * 3, sizeof(int16_t));
    if (!c->strip || !c->sx_lut || !c->row_rgb || !c->err_cur || !c->err_next) {
        printf("[JPG] malloc failed (strip %u bytes)\r\n", (unsigned)(c->sw * strip_h * 3));
        ret = JPG_ERR_NOMEM;
        goto done;
    }
    for (uint16_t x = 0; x < c->tw; x++) {
        uint32_t sx = c->x0 + (uint32_t)x * c->num / c->den;
        c->sx_lut[x] = (uint16_t)((sx >= c->sw) ? (uint32_t)c->sw - 1 : sx);
    }

    printf("[JPG] %lu bytes, %ux%u, MCU %ux%u -> descale 1/%d (%ux%u) -> %ux%u, crop at (%lu,%lu)\r\n",
           (unsigned long)fsize, jd.width, jd.height, jd.msx * 8, jd.msy * 8, 1 << scale,
           c->sw, c->sh, c->tw, c->th, (unsigned long)c->x0, (unsigned long)c->y0);

    watchdog_update();
    GUI_DitherClearViewport();
    c->resize=GUI_ResizeCreate(c->sw,c->sh,c->tw,c->th,jpg_resize_row,jpg_resize_tick,c);
    if(c->resize){
        GUI_Viewport v=GUI_ResizeViewport(c->resize);
        GUI_DitherSetViewport(c->tw,c->th,v.left,v.top,v.width,v.height,v.black);
    }else if(GUI_ResizeIsFit()){
        printf("[JPG] fit resize unavailable; image skipped rather than cropped\r\n");
        ret=JPG_ERR_NOMEM;goto done;
    }
    printf("[JPG] resize: %s\r\n",c->resize?"bicubic":"nearest fallback (memory/geometry)");
    watchdog_update();
    if(c->expired){ret=JPG_ERR_TIMEOUT;goto done;}
    if(!GUI_RenderContinue()){ret=JDR_INTR;goto done;}
    jr = jd_decomp(&jd, jpg_out, scale);
    if (jr != JDR_OK) {
        printf("[JPG] jd_decomp error %d: %s (row %u/%u)\r\n", jr, GUI_JpgErrorStr(jr), c->next_oy, c->th);
        ret = jr;
        goto done;
    }
    if (c->next_oy < c->th || (c->resize && !GUI_ResizeComplete(c->resize))) {
        printf("[JPG] error: only %u/%u rows produced\r\n", c->next_oy, c->th);
        ret = JDR_FMT1;
        goto done;
    }

    uint64_t t_end = time_us_64();
    uint32_t ms_total   = (uint32_t)((t_end - t_start) / 1000);
    uint32_t ms_prepare = (uint32_t)((t_prepared - t_start) / 1000);
    uint32_t ms_read    = (uint32_t)(c->t_read_us / 1000);
    uint32_t ms_dither  = (uint32_t)(c->t_dither_us / 1000);
    uint32_t ms_decode  = ms_total - ms_prepare;
    ms_decode = (ms_decode > ms_read + ms_dither) ? ms_decode - ms_read - ms_dither : 0;
    printf("[JPG] time: total %lu ms = open+header %lu + SD read %lu + decode %lu + resample/dither %lu\r\n",
           (unsigned long)ms_total, (unsigned long)ms_prepare, (unsigned long)ms_read,
           (unsigned long)ms_decode, (unsigned long)ms_dither);

done:
    if (c->expired) ret = JPG_ERR_TIMEOUT;
    f_close(&c->fil);
    free(work);
    GUI_ResizeFree(c->resize);
    free(c->strip);
    free(c->sx_lut);
    free(c->row_rgb);
    free(c->err_cur);
    free(c->err_next);
    free(c);
    return ret;
}
