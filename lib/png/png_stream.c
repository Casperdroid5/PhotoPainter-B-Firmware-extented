/* Bounded, sequential PNG parser for PhotoPainter B.
 * DEFLATE by miniz (separate upstream MIT-licensed sources).
 * No full image allocation, no file writes, no persistent state.
 */
#include "png_stream.h"
#include "miniz.h"
#include <stdlib.h>
#include <string.h>

#define IN_SIZE 4096u
#define DICT_SIZE TINFL_LZ_DICT_SIZE

typedef struct {
    const pp_png_io *io;
    size_t remaining, row_bytes, row_pos, dict_pos;
    uint32_t y;
    uint8_t filter, bpp;
    bool got_ihdr, got_plte, got_trns, got_idat, closed_idat, zdone;
    pp_png_info info;
    tinfl_decompressor inflater;
    uint8_t input[IN_SIZE], dict[DICT_SIZE];
    uint8_t *rows, *cur, *prev;
} png_state;

static uint32_t be32(const uint8_t *p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}
static uint16_t be16(const uint8_t *p) {
    return (uint16_t)(((uint16_t)p[0] << 8) | p[1]);
}
static pp_png_result read_bytes(png_state *s, void *p, size_t n) {
    if (n > s->remaining) return PP_PNG_FORMAT;
    if (!s->io->tick(s->io->user)) return PP_PNG_TIMEOUT;
    if (!s->io->read(s->io->user, p, n)) return PP_PNG_IO;
    s->remaining -= n;
    return PP_PNG_OK;
}
static uint8_t paeth(uint8_t a, uint8_t b, uint8_t c) {
    int p = (int)a + b - c, da = abs(p-a), db = abs(p-b), dc = abs(p-c);
    return da <= db && da <= dc ? a : db <= dc ? b : c;
}

static pp_png_result header(png_state *s, const uint8_t *d) {
    pp_png_info *i = &s->info;
    i->width = be32(d); i->height = be32(d+4);
    i->depth = d[8]; i->type = d[9];
    if (!i->width || !i->height || d[10] || d[11] || d[12] > 1) return PP_PNG_FORMAT;
    if (i->width > PP_PNG_MAX_SIDE || i->height > PP_PNG_MAX_SIDE ||
        i->width > PP_PNG_MAX_PIXELS / i->height) return PP_PNG_LIMIT;
    if (d[12] == 1 || i->depth == 16) return PP_PNG_UNSUPPORTED;
    switch (i->type) {
        case 0: case 3: i->channels = 1; break;
        case 2: i->channels = 3; break;
        case 4: i->channels = 2; break;
        case 6: i->channels = 4; break;
        default: return PP_PNG_FORMAT;
    }
    if (i->depth != 8 &&
        !((i->type == 0 || i->type == 3) && (i->depth == 1 || i->depth == 2 || i->depth == 4)))
        return PP_PNG_FORMAT;
    s->row_bytes = ((size_t)i->width * i->channels * i->depth + 7) / 8;
    s->bpp = (uint8_t)((i->channels * i->depth + 7) / 8);
    s->rows = calloc(2, s->row_bytes);
    if (!s->rows) return PP_PNG_NOMEM;
    s->cur = s->rows; s->prev = s->rows + s->row_bytes;
    s->got_ihdr = true;
    return PP_PNG_OK;
}
static unsigned sample(const uint8_t *p, uint32_t x, unsigned depth) {
    unsigned shift = 8 - depth - ((x * depth) & 7);
    return (p[(x * depth) >> 3] >> shift) & ((1u << depth) - 1);
}
bool pp_png_rgb(const pp_png_info *i, const uint8_t *row, uint32_t x, uint8_t rgb[3]) {
    if (x >= i->width) return false;
    unsigned r, g, b, a = 255;
    const uint8_t *p = row + (i->depth == 8 ? (size_t)x * i->channels : 0);
    switch (i->type) {
        case 0: {
            unsigned v = sample(row, x, i->depth);
            r = g = b = v * 255 / ((1u << i->depth) - 1);
            if (i->transparent && v == i->trns[0]) a = 0;
            break;
        }
        case 2:
            r = p[0]; g = p[1]; b = p[2];
            if (i->transparent && r == i->trns[0] && g == i->trns[1] && b == i->trns[2]) a = 0;
            break;
        case 3: {
            unsigned v = sample(row, x, i->depth);
            if (v >= i->palette_count) return false;
            r = i->palette[v][0]; g = i->palette[v][1]; b = i->palette[v][2]; a = i->palette[v][3];
            break;
        }
        case 4: r = g = b = p[0]; a = p[1]; break;
        case 6: r = p[0]; g = p[1]; b = p[2]; a = p[3]; break;
        default: return false;
    }
    rgb[0] = (uint8_t)((r*a + 255*(255-a) + 127) / 255);
    rgb[1] = (uint8_t)((g*a + 255*(255-a) + 127) / 255);
    rgb[2] = (uint8_t)((b*a + 255*(255-a) + 127) / 255);
    return true;
}

/* Consume decompressed bytes into two scanlines; only complete rows are exposed. */
static pp_png_result consume(png_state *s, const uint8_t *p, size_t n) {
    while (n) {
        if (s->y >= s->info.height) return PP_PNG_FORMAT;
        if (s->row_pos == 0) {
            s->filter = *p++; n--; s->row_pos = 1;
            if (s->filter > 4) return PP_PNG_FORMAT;
        }
        size_t used = s->row_pos - 1, take = s->row_bytes - used;
        if (take > n) take = n;
        memcpy(s->cur + used, p, take);
        s->row_pos += take; p += take; n -= take;
        if (s->row_pos != s->row_bytes + 1) continue;
        if (s->filter) {
            for (size_t k = 0; k < s->row_bytes; k++) {
                uint8_t left = k >= s->bpp ? s->cur[k-s->bpp] : 0;
                uint8_t up = s->prev[k], ul = k >= s->bpp ? s->prev[k-s->bpp] : 0;
                switch (s->filter) {
                    case 1: s->cur[k] += left; break;
                    case 2: s->cur[k] += up; break;
                    case 3: s->cur[k] += ((unsigned)left + up) / 2; break;
                    case 4: s->cur[k] += paeth(left, up, ul); break;
                }
            }
        }
        if (!s->io->tick(s->io->user)) return PP_PNG_TIMEOUT;
        if (!s->io->row(s->io->user, &s->info, s->y++, s->cur)) return PP_PNG_RENDER;
        uint8_t *tmp = s->prev; s->prev = s->cur; s->cur = tmp;
        s->row_pos = 0;
    }
    return PP_PNG_OK;
}

/* Circular 32 KiB dictionary. Output lengths end at ring boundary as tinfl requires. */
static pp_png_result inflate_data(png_state *s, const uint8_t *p, size_t n) {
    if (s->zdone) return n ? PP_PNG_DEFLATE : PP_PNG_OK;
    for (;;) {
        if (!s->io->tick(s->io->user)) return PP_PNG_TIMEOUT;
        size_t in = n, out = DICT_SIZE - s->dict_pos;
        tinfl_status status = tinfl_decompress(&s->inflater, p, &in, s->dict,
            s->dict + s->dict_pos, &out, TINFL_FLAG_PARSE_ZLIB_HEADER | TINFL_FLAG_HAS_MORE_INPUT);
        if (status < 0 || in > n || out > DICT_SIZE-s->dict_pos) return PP_PNG_DEFLATE;
        pp_png_result r = consume(s, s->dict+s->dict_pos, out);
        if (r) return r;
        s->dict_pos = (s->dict_pos + out) & (DICT_SIZE-1);
        p += in; n -= in;
        if (status == TINFL_STATUS_DONE) {
            s->zdone = true;
            return n ? PP_PNG_DEFLATE : PP_PNG_OK;
        }
        if (status == TINFL_STATUS_NEEDS_MORE_INPUT) return n ? PP_PNG_DEFLATE : PP_PNG_OK;
        if (!in && !out) return PP_PNG_DEFLATE;
    }
}

static pp_png_result parse(png_state *s) {
    uint8_t h[8], crc_bytes[4];
    static const uint8_t sig[8] = {137,80,78,71,13,10,26,10};
    pp_png_result r = read_bytes(s, h, 8);
    if (r) return r;
    if (memcmp(h, sig, 8)) return PP_PNG_FORMAT;
    for (;;) {
        if ((r = read_bytes(s, h, 8))) return r;
        uint32_t n = be32(h), crc = (uint32_t)mz_crc32(0, h+4, 4);
        if (n > 0x7fffffffu || s->remaining < 4 || n > s->remaining-4) return PP_PNG_FORMAT;
        const uint8_t *type = h+4;
        for (int k = 0; k < 4; k++)
            if (!((type[k] >= 'A' && type[k] <= 'Z') || (type[k] >= 'a' && type[k] <= 'z'))) return PP_PNG_FORMAT;
        if (type[2] & 32) return PP_PNG_FORMAT;
        bool ihdr = !memcmp(type, "IHDR", 4), plte = !memcmp(type, "PLTE", 4);
        bool trns = !memcmp(type, "tRNS", 4), idat = !memcmp(type, "IDAT", 4), iend = !memcmp(type, "IEND", 4);
        if (!s->got_ihdr && !ihdr) return PP_PNG_FORMAT;
        if (ihdr && (s->got_ihdr || n != 13)) return PP_PNG_FORMAT;
        if (plte && (s->got_plte || s->got_trns || s->got_idat || !n || n > 768 || n%3 ||
                     s->info.type == 0 || s->info.type == 4)) return PP_PNG_FORMAT;
        if (trns && (s->got_trns || s->got_idat ||
            !((s->info.type == 0 && n == 2) || (s->info.type == 2 && n == 6) ||
              (s->info.type == 3 && s->got_plte && n && n <= s->info.palette_count)))) return PP_PNG_FORMAT;
        if (idat && (s->closed_idat || (s->info.type == 3 && !s->got_plte))) return PP_PNG_FORMAT;
        if (s->got_idat && !idat) s->closed_idat = true;
        if (iend && (n || !s->got_idat || !s->zdone || s->y != s->info.height || s->row_pos))
            return PP_PNG_FORMAT;
        if (!ihdr && !plte && !trns && !idat && !iend && !(type[0] & 32)) return PP_PNG_UNSUPPORTED;
        if (idat) s->got_idat = true;
        uint32_t left = n;
        while (left) {
            size_t take = left > IN_SIZE ? IN_SIZE : left;
            if ((r = read_bytes(s, s->input, take))) return r;
            crc = (uint32_t)mz_crc32(crc, s->input, take);
            if (idat && (r = inflate_data(s, s->input, take))) return r;
            left -= (uint32_t)take;
        }
        if ((r = read_bytes(s, crc_bytes, 4))) return r;
        if (crc != be32(crc_bytes)) return PP_PNG_CRC;
        if (ihdr && (r = header(s, s->input))) return r;
        if (plte) {
            s->info.palette_count = (uint16_t)(n/3);
            if (s->info.type == 3 && s->info.palette_count > (1u << s->info.depth)) return PP_PNG_FORMAT;
            for (unsigned k = 0; k < s->info.palette_count; k++) {
                memcpy(s->info.palette[k], s->input + k*3, 3);
                s->info.palette[k][3] = 255;
            }
            s->got_plte = true;
        }
        if (trns) {
            if (s->info.type == 3) {
                for (unsigned k = 0; k < n; k++) s->info.palette[k][3] = s->input[k];
            } else {
                for (unsigned k = 0; k < n/2; k++) {
                    s->info.trns[k] = be16(s->input + k*2);
                    if (s->info.trns[k] >= (1u << s->info.depth)) return PP_PNG_FORMAT;
                }
                s->info.transparent = true;
            }
            s->got_trns = true;
        }
        if (iend) return s->remaining ? PP_PNG_FORMAT : PP_PNG_OK;
    }
}

pp_png_result pp_png_decode(const pp_png_io *io, size_t file_size) {
    if (!io || !io->read || !io->tick || !io->row) return PP_PNG_FORMAT;
    if (file_size > PP_PNG_MAX_FILE) return PP_PNG_LIMIT;
    if (file_size < 33) return PP_PNG_FORMAT;
    png_state *s = calloc(1, sizeof(*s));
    if (!s) return PP_PNG_NOMEM;
    s->io = io; s->remaining = file_size;
    tinfl_init(&s->inflater);
    pp_png_result r = parse(s);
    free(s->rows); free(s);
    return r;
}
const char *pp_png_error(pp_png_result r) {
    switch (r) {
        case PP_PNG_OK: return "OK";
        case PP_PNG_IO: return "SD read failed";
        case PP_PNG_FORMAT: return "invalid or incomplete PNG";
        case PP_PNG_UNSUPPORTED: return "unsupported PNG format";
        case PP_PNG_LIMIT: return "PNG exceeds size limit";
        case PP_PNG_NOMEM: return "not enough RAM";
        case PP_PNG_CRC: return "PNG chunk checksum failed";
        case PP_PNG_DEFLATE: return "invalid zlib stream";
        case PP_PNG_TIMEOUT: return "PNG time budget exceeded";
        case PP_PNG_RENDER: return "PNG rendering failed";
        default: return "unknown PNG error";
    }
}
