// Textures: decoding the GameCube's texture formats from guest memory into RGBA, and a
// cache of the resulting OpenGL textures.
//
// All formats are stored in tiles (4x4, 8x4 or 8x8 texels), row by row, big-endian. The
// formats are public knowledge (YAGCD, Dolphin's TextureDecoder).
#include <stdlib.h>
#include <string.h>

#include "gl.h"
#include "guest/guest.h"
#include "gx.h"

enum { FMT_I4, FMT_I8, FMT_IA4, FMT_IA8, FMT_RGB565, FMT_RGB5A3, FMT_RGBA8, FMT_C4 = 8, FMT_C8, FMT_C14X2, FMT_CMPR = 14 };

static void rgb565(unsigned v, uint8_t *out) {
    out[0] = (uint8_t)(((v >> 11) & 31) * 255 / 31), out[1] = (uint8_t)(((v >> 5) & 63) * 255 / 63);
    out[2] = (uint8_t)((v & 31) * 255 / 31), out[3] = 255;
}

static void rgb5a3(unsigned v, uint8_t *out) {
    if (v & 0x8000) {  // opaque, 5 bits a channel
        out[0] = (uint8_t)(((v >> 10) & 31) * 255 / 31), out[1] = (uint8_t)(((v >> 5) & 31) * 255 / 31);
        out[2] = (uint8_t)((v & 31) * 255 / 31), out[3] = 255;
    } else {  // 3 bits of alpha, 4 bits a channel
        out[3] = (uint8_t)(((v >> 12) & 7) * 255 / 7);
        out[0] = (uint8_t)(((v >> 8) & 15) * 17), out[1] = (uint8_t)(((v >> 4) & 15) * 17), out[2] = (uint8_t)((v & 15) * 17);
    }
}

// One palette entry (palette formats: 0 IA8, 1 RGB565, 2 RGB5A3).
static void palette_color(const uint8_t *palette, unsigned palette_format, unsigned index, uint8_t *out) {
    if (!palette) {
        out[0] = out[1] = out[2] = (uint8_t)index, out[3] = 255;
        return;
    }
    unsigned v = (unsigned)palette[2 * index] << 8 | palette[2 * index + 1];
    if (palette_format == 0)
        out[0] = out[1] = out[2] = (uint8_t)(v & 0xFF), out[3] = (uint8_t)(v >> 8);
    else if (palette_format == 1)
        rgb565(v, out);
    else
        rgb5a3(v, out);
}

// Bytes of one image of the given size (tiles are padded to whole tiles).
static uint32_t encoded_size(unsigned width, unsigned height, unsigned format) {
    unsigned w8 = (width + 7) & ~7u, h8 = (height + 7) & ~7u, w4 = (width + 3) & ~3u, h4 = (height + 3) & ~3u;
    switch (format) {
    case FMT_I4: case FMT_C4: case FMT_CMPR: return w8 * h8 / 2;
    case FMT_I8: case FMT_IA4: case FMT_C8: return w8 * h4;
    case FMT_RGBA8: return w4 * h4 * 4;
    default: return w4 * h4 * 2;
    }
}

static void put(uint8_t *rgba, unsigned width, unsigned height, unsigned x, unsigned y, const uint8_t *texel) {
    if (x < width && y < height)
        memcpy(rgba + 4 * ((size_t)y * width + x), texel, 4);
}

static void decode(const uint8_t *src, unsigned width, unsigned height, unsigned format, const uint8_t *palette,
                   unsigned palette_format, uint8_t *rgba) {
    uint8_t t[4];
    unsigned tile_w = (format == FMT_I4 || format == FMT_C4 || format == FMT_CMPR || format == FMT_I8 || format == FMT_IA4 || format == FMT_C8) ? 8 : 4;
    unsigned tile_h = (format == FMT_I4 || format == FMT_C4 || format == FMT_CMPR) ? 8 : 4;
    for (unsigned ty = 0; ty < height; ty += tile_h)
        for (unsigned tx = 0; tx < width; tx += tile_w) {
            switch (format) {
            case FMT_I4:
            case FMT_C4:
                for (unsigned y = 0; y < 8; y++)
                    for (unsigned x = 0; x < 8; x++) {
                        unsigned v = (src[y * 4 + x / 2] >> ((x & 1) ? 0 : 4)) & 15;
                        if (format == FMT_I4)
                            t[0] = t[1] = t[2] = t[3] = (uint8_t)(v * 17);
                        else
                            palette_color(palette, palette_format, v, t);
                        put(rgba, width, height, tx + x, ty + y, t);
                    }
                src += 32;
                break;
            case FMT_I8:
            case FMT_C8:
            case FMT_IA4:
                for (unsigned y = 0; y < 4; y++)
                    for (unsigned x = 0; x < 8; x++) {
                        unsigned v = src[y * 8 + x];
                        if (format == FMT_I8)
                            t[0] = t[1] = t[2] = t[3] = (uint8_t)v;
                        else if (format == FMT_IA4)
                            t[0] = t[1] = t[2] = (uint8_t)((v & 15) * 17), t[3] = (uint8_t)((v >> 4) * 17);
                        else
                            palette_color(palette, palette_format, v, t);
                        put(rgba, width, height, tx + x, ty + y, t);
                    }
                src += 32;
                break;
            case FMT_IA8:
            case FMT_RGB565:
            case FMT_RGB5A3:
            case FMT_C14X2:
                for (unsigned y = 0; y < 4; y++)
                    for (unsigned x = 0; x < 4; x++) {
                        unsigned v = (unsigned)src[(y * 4 + x) * 2] << 8 | src[(y * 4 + x) * 2 + 1];
                        if (format == FMT_IA8)
                            t[0] = t[1] = t[2] = (uint8_t)(v & 0xFF), t[3] = (uint8_t)(v >> 8);
                        else if (format == FMT_RGB565)
                            rgb565(v, t);
                        else if (format == FMT_RGB5A3)
                            rgb5a3(v, t);
                        else
                            palette_color(palette, palette_format, v & 0x3FFF, t);
                        put(rgba, width, height, tx + x, ty + y, t);
                    }
                src += 32;
                break;
            case FMT_RGBA8:  // 16 alpha/red pairs, then 16 green/blue pairs
                for (unsigned y = 0; y < 4; y++)
                    for (unsigned x = 0; x < 4; x++) {
                        unsigned i = y * 4 + x;
                        t[3] = src[i * 2], t[0] = src[i * 2 + 1], t[1] = src[32 + i * 2], t[2] = src[32 + i * 2 + 1];
                        put(rgba, width, height, tx + x, ty + y, t);
                    }
                src += 64;
                break;
            case FMT_CMPR:  // four 4x4 blocks of two 565 colours and sixteen 2-bit choices (as DXT1)
                for (unsigned block = 0; block < 4; block++, src += 8) {
                    unsigned c0 = (unsigned)src[0] << 8 | src[1], c1 = (unsigned)src[2] << 8 | src[3];
                    uint8_t colors[4][4];
                    rgb565(c0, colors[0]);
                    rgb565(c1, colors[1]);
                    for (int k = 0; k < 3; k++) {
                        if (c0 > c1) {
                            colors[2][k] = (uint8_t)((2 * colors[0][k] + colors[1][k]) / 3);
                            colors[3][k] = (uint8_t)((colors[0][k] + 2 * colors[1][k]) / 3);
                        } else {
                            colors[2][k] = (uint8_t)((colors[0][k] + colors[1][k]) / 2);
                            colors[3][k] = colors[2][k];
                        }
                    }
                    colors[2][3] = 255, colors[3][3] = c0 > c1 ? 255 : 0;
                    for (unsigned y = 0; y < 4; y++)
                        for (unsigned x = 0; x < 4; x++)
                            put(rgba, width, height, tx + (block & 1) * 4 + x, ty + (block >> 1) * 4 + y,
                                colors[(src[4 + y] >> (6 - 2 * x)) & 3]);
                }
                break;
            default:
                t[0] = 255, t[1] = 0, t[2] = 255, t[3] = 255;  // unknown format: magenta
                for (unsigned y = 0; y < tile_h; y++)
                    for (unsigned x = 0; x < tile_w; x++)
                        put(rgba, width, height, tx + x, ty + y, t);
                src += 32;
            }
        }
}

// --- Cache -----------------------------------------------------------------------
// A texture is recognised by where it is, its size and format, and a checksum of its data
// (the game can change a texture in place).

typedef struct {
    uint32_t address, palette_address, checksum;
    uint16_t width, height;
    uint8_t format, palette_format;
    GLuint texture;
    uint32_t mode;  // sampling parameters last set (BP mode register), or ~0
    unsigned checked;  // the frame its data was last compared with guest memory
} Cached;

static GLuint bound[8];  // the texture bound to each unit

// For code that binds a texture of its own (the picture buffers, when a frame is shown or
// the bitwise pass is drawn): the next draw binds its textures again.
void gx_texture_forget_bound(void) { memset(bound, 0, sizeof bound); }

static Cached *cache;
static unsigned cache_count, cache_room;

static uint32_t checksum(const uint8_t *data, uint32_t size) {
    uint32_t sum = size, step = size / 512 + 1;
    for (uint32_t i = 0; i + 4 <= size; i += step * 4)
        sum = sum * 31 + ((uint32_t)data[i] << 24 | (uint32_t)data[i + 1] << 16 | (uint32_t)data[i + 2] << 8 | data[i + 3]);
    return sum;
}

void gx_texture_invalidate_all(void) {}  // the checksum notices changes; nothing to drop

// A palette load: BP 0x64 holds its source address, BP 0x65 the destination slot and size.
void gx_texture_load_palette(void) {
    uint32_t slot = gx.bp[0x65] & 0x3FF;
    gx.palette_source[slot] = 0x80000000u | ((gx.bp[0x64] & 0x1FFFFF) << 5);
}

unsigned gx_texture_bind(unsigned unit) {
    unsigned base = unit < 4 ? 0x80 : 0xA0, i = unit & 3;
    uint32_t mode = gx.bp[base + i], image0 = gx.bp[base + 8 + i], image3 = gx.bp[base + 0x14 + i], tlut = gx.bp[base + 0x18 + i];
    unsigned width = (image0 & 0x3FF) + 1, height = ((image0 >> 10) & 0x3FF) + 1, format = (image0 >> 20) & 0xF;
    uint32_t address = 0x80000000u | ((image3 & 0xFFFFFF) << 5);
    uint32_t size = encoded_size(width, height, format);
    const uint8_t *data = g_ptr(address, size);
    if (!data)
        return 0;
    bool paletted = format == FMT_C4 || format == FMT_C8 || format == FMT_C14X2;
    uint32_t palette_address = paletted ? gx.palette_source[tlut & 0x3FF] : 0;
    unsigned palette_format = (tlut >> 10) & 3;
    const uint8_t *palette = palette_address ? g_ptr(palette_address, format == FMT_C4 ? 32 : format == FMT_C8 ? 512 : 0x8000) : NULL;
    Cached *found = NULL;
    static unsigned last;
    if (last < cache_count && cache[last].address == address && cache[last].width == width && cache[last].height == height &&
        cache[last].format == format && cache[last].palette_address == palette_address && cache[last].palette_format == palette_format)
        found = &cache[last];
    for (unsigned k = 0; k < cache_count && !found; k++)
        if (cache[k].address == address && cache[k].width == width && cache[k].height == height &&
            cache[k].format == format && cache[k].palette_address == palette_address && cache[k].palette_format == palette_format)
            found = &cache[k], last = k;
    // The data is compared with guest memory once a frame (the game can change a texture in place).
    unsigned frame = gx_draw_frames() + 1;
    uint32_t sum = found && found->checked == frame ? found->checksum
                   : checksum(data, size) + (palette ? checksum(palette, format == FMT_C4 ? 32 : 512) : 0);
    if (!found) {
        if (cache_count == cache_room) {
            cache_room = cache_room ? cache_room * 2 : 256;
            cache = realloc(cache, cache_room * sizeof *cache);
        }
        found = &cache[cache_count++];
        *found = (Cached){address, palette_address, sum + 1, (uint16_t)width, (uint16_t)height, (uint8_t)format, (uint8_t)palette_format, 0, ~0u, 0};
        last = cache_count - 1;
        glGenTextures(1, &found->texture);
    }
    found->checked = frame;
    if (bound[unit] != found->texture || found->checksum != sum || found->mode != mode) {
        glActiveTexture(GL_TEXTURE0 + unit);
        glBindTexture(GL_TEXTURE_2D, found->texture);
        bound[unit] = found->texture;
    }
    if (found->checksum != sum) {
        uint8_t *rgba = malloc((size_t)width * height * 4);
        decode(data, width, height, format, palette, palette_format, rgba);
        gx_profile.texture_uploads++;
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, (GLsizei)width, (GLsizei)height, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
        free(rgba);
        found->checksum = sum;
    }
    if (found->mode == mode)
        return found->texture;
    found->mode = mode;
    // Wrap: 0 clamp, 1 repeat, 2 mirror. Filtering: nearest or linear (mipmaps are not used yet).
    static const GLint wrap[4] = {GL_CLAMP_TO_EDGE, GL_REPEAT, GL_MIRRORED_REPEAT, GL_REPEAT};
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrap[mode & 3]);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrap[(mode >> 2) & 3]);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, (mode & 0x10) ? GL_LINEAR : GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, ((mode >> 5) & 4) ? GL_LINEAR : GL_NEAREST);
    return found->texture;
}
