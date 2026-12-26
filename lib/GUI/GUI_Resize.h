#ifndef GUI_RESIZE_H
#define GUI_RESIZE_H
#include <stdint.h>
#include <stdbool.h>
typedef struct GUI_Resize GUI_Resize;
typedef struct { uint16_t left,top,width,height; bool black; } GUI_Viewport;
/* Per-boot configuration, default legacy cover. */
void GUI_ResizeSetFit(bool fit,bool black);
bool GUI_ResizeIsFit(void);
bool GUI_ResizeBlackBorder(void);
GUI_Viewport GUI_ResizeViewport(const GUI_Resize *s);
typedef bool (*GUI_ResizeTick)(void *user);
typedef bool (*GUI_ResizeOutput)(void *user, uint16_t y, const uint8_t *rgb);
/* Centre-crop-to-cover with antialiased separable bicubic filtering.
 * Rows are submitted in ascending source order. No full RGB frame is needed. */
GUI_Resize *GUI_ResizeCreate(uint32_t sw,uint32_t sh,uint16_t tw,uint16_t th,
                            GUI_ResizeOutput output,GUI_ResizeTick tick,void *user);
bool GUI_ResizeNeedsRow(const GUI_Resize *s,uint32_t y);
bool GUI_ResizePush(GUI_Resize *s,uint32_t y,const uint8_t *rgb);
bool GUI_ResizeComplete(const GUI_Resize *s);
void GUI_ResizeFree(GUI_Resize *s);
#endif
