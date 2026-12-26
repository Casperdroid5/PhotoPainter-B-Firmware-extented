#ifndef PP_SLIDES_H
#define PP_SLIDES_H
#include <stdint.h>
#include <stdbool.h>
#define PP_SLIDE_PATH_MAX 100
#define PP_SLIDE_LINE_MAX (2*PP_SLIDE_PATH_MAX+4)
typedef enum { PP_PORTRAIT_AUTO, PP_PORTRAIT_PAIR, PP_PORTRAIT_SKIP } PP_PortraitMode;
typedef bool (*PP_SlideEmit)(void *user,const char *first,const char *second,bool portrait);
typedef struct {
    PP_PortraitMode mode;
    char pending[PP_SLIDE_PATH_MAX];
    PP_SlideEmit emit;
    void *user;
} PP_SlideBuilder;
void PP_SlideBuilderInit(PP_SlideBuilder *b,PP_PortraitMode mode,PP_SlideEmit emit,void *user);
bool PP_SlideAdd(PP_SlideBuilder *b,const char *path,bool portrait);
bool PP_SlideFinish(PP_SlideBuilder *b);
bool PP_SlideParse(char *line,char first[PP_SLIDE_PATH_MAX],char second[PP_SLIDE_PATH_MAX],bool *portrait);
/* Screen is fixed landscape 800x480 for pair mode; divider 0..16 px. */
typedef struct {uint16_t left,top,width,height;} PP_SlideRect;
bool PP_SlideRects(bool two,uint16_t divider,PP_SlideRect *a,PP_SlideRect *b);
#endif
