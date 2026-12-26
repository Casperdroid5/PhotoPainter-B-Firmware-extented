#ifndef PP_PNG_STREAM_H
#define PP_PNG_STREAM_H
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#define PP_PNG_MAX_SIDE 8192u
#define PP_PNG_MAX_PIXELS (24u * 1024u * 1024u)
#define PP_PNG_MAX_FILE (64u * 1024u * 1024u)

typedef enum {
    PP_PNG_OK = 0, PP_PNG_IO, PP_PNG_FORMAT, PP_PNG_UNSUPPORTED,
    PP_PNG_LIMIT, PP_PNG_NOMEM, PP_PNG_CRC, PP_PNG_DEFLATE,
    PP_PNG_TIMEOUT, PP_PNG_RENDER
} pp_png_result;

typedef struct {
    uint32_t width, height;
    uint8_t depth, type, channels;
    uint16_t palette_count;
    uint8_t palette[256][4];
    bool transparent;
    uint16_t trns[3];
} pp_png_info;

typedef struct {
    void *user;
    /* Exact reads; return false on EOF or error. */
    bool (*read)(void *user, void *out, size_t count);
    /* Return false to abort; called at bounded read/decode intervals. */
    bool (*tick)(void *user);
    bool (*row)(void *user, const pp_png_info *info, uint32_t y, const uint8_t *row);
} pp_png_io;

pp_png_result pp_png_decode(const pp_png_io *io, size_t file_size);
const char *pp_png_error(pp_png_result result);
/* Retrieve one source pixel, compositing transparency onto white. */
bool pp_png_rgb(const pp_png_info *info, const uint8_t *row, uint32_t x, uint8_t rgb[3]);
#endif
