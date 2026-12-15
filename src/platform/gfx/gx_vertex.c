// Vertices: reading them as the CP registers lay them out, into one fixed layout
// (GxVertex). The GameCube's transform stage (position and normal by matrix, the two lit
// colour channels, texture-coordinate generation) runs in the vertex shader, gx_shader.c.
#include <string.h>

#include "guest/guest.h"
#include "gx.h"

enum { ATTR_NONE, ATTR_DIRECT, ATTR_INDEX8, ATTR_INDEX16 };
enum { ARRAY_POS, ARRAY_NRM, ARRAY_CLR0, ARRAY_CLR1, ARRAY_TEX0 };

static const uint8_t component_size[8] = {1, 1, 2, 2, 4, 4, 4, 4};  // u8, s8, u16, s16, f32
static const uint8_t color_size[8] = {2, 3, 4, 2, 3, 4, 4, 4};      // 565, 888, 888x, 4444, 6666, 8888

// The layout of one vertex format, unpacked from the CP registers.
typedef struct {
    uint8_t matrix_index[9];  // 1 if the vertex carries a matrix index: position, then tex 0-7
    uint8_t pos, nrm, clr[2], tex[8];          // ATTR_*
    uint8_t pos_count, pos_format, pos_shift;  // count: 2 or 3 components
    uint8_t nrm_count, nrm_format, nrm_index3;
    uint8_t clr_format[2];
    uint8_t tex_count[8], tex_format[8], tex_shift[8];
    unsigned size;
} Layout;

static void layout_of(unsigned format, Layout *l) {
    uint32_t lo = gx.cp[0x50], hi = gx.cp[0x60];
    uint32_t a = gx.cp[0x70 + format], b = gx.cp[0x80 + format], c = gx.cp[0x90 + format];
    memset(l, 0, sizeof *l);
    for (int i = 0; i < 9; i++)
        l->matrix_index[i] = (lo >> i) & 1;
    l->pos = (lo >> 9) & 3, l->nrm = (lo >> 11) & 3, l->clr[0] = (lo >> 13) & 3, l->clr[1] = (lo >> 15) & 3;
    for (int i = 0; i < 8; i++)
        l->tex[i] = (hi >> (2 * i)) & 3;
    l->pos_count = (a & 1) ? 3 : 2, l->pos_format = (a >> 1) & 7, l->pos_shift = (a >> 4) & 31;
    l->nrm_count = ((a >> 9) & 1) ? 9 : 3, l->nrm_format = (a >> 10) & 7, l->nrm_index3 = (a >> 31) & 1;
    l->clr_format[0] = (a >> 14) & 7, l->clr_format[1] = (a >> 18) & 7;
    const uint32_t tex_bits[8][3] = {  // count bit, format field, shift field
        {(a >> 21) & 1, (a >> 22) & 7, (a >> 25) & 31}, {b & 1, (b >> 1) & 7, (b >> 4) & 31},
        {(b >> 9) & 1, (b >> 10) & 7, (b >> 13) & 31},  {(b >> 18) & 1, (b >> 19) & 7, (b >> 22) & 31},
        {(b >> 27) & 1, (b >> 28) & 7, c & 31},         {(c >> 5) & 1, (c >> 6) & 7, (c >> 9) & 31},
        {(c >> 14) & 1, (c >> 15) & 7, (c >> 18) & 31}, {(c >> 23) & 1, (c >> 24) & 7, (c >> 27) & 31}};
    for (int i = 0; i < 8; i++)
        l->tex_count[i] = tex_bits[i][0] ? 2 : 1, l->tex_format[i] = (uint8_t)tex_bits[i][1], l->tex_shift[i] = (uint8_t)tex_bits[i][2];

    unsigned size = 0;
    for (int i = 0; i < 9; i++)
        size += l->matrix_index[i];
#define ADD(kind, direct) size += (kind) == ATTR_DIRECT ? (unsigned)(direct) : (kind) == ATTR_INDEX8 ? 1u : (kind) == ATTR_INDEX16 ? 2u : 0u
    ADD(l->pos, component_size[l->pos_format] * l->pos_count);
    if (l->nrm > ATTR_DIRECT && l->nrm_index3 && l->nrm_count == 9)
        size += 2u * (l->nrm - 1u);  // three indices in place of one
    ADD(l->nrm, component_size[l->nrm_format] * l->nrm_count);
    ADD(l->clr[0], color_size[l->clr_format[0]]);
    ADD(l->clr[1], color_size[l->clr_format[1]]);
    for (int i = 0; i < 8; i++)
        ADD(l->tex[i], component_size[l->tex_format[i]] * l->tex_count[i]);
#undef ADD
    l->size = size;
}

unsigned gx_vertex_size(unsigned format) {
    Layout l;
    layout_of(format, &l);
    return l.size;
}

// --- Reading attributes ----------------------------------------------------------

static float component(const uint8_t *p, unsigned format, unsigned shift) {
    float scale = 1.0f / (float)(1u << shift);
    switch (format) {
    case 0: return (float)p[0] * scale;
    case 1: return (float)(int8_t)p[0] * scale;
    case 2: return (float)(uint16_t)(p[0] << 8 | p[1]) * scale;
    case 3: return (float)(int16_t)(p[0] << 8 | p[1]) * scale;
    default: return gx_float((uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]);
    }
}

static void read_color(const uint8_t *p, unsigned format, uint8_t rgba[4]) {
    unsigned v;
    switch (format) {
    case 0:  // RGB565
        v = (unsigned)p[0] << 8 | p[1];
        rgba[0] = (uint8_t)((v >> 11) * 255 / 31), rgba[1] = (uint8_t)(((v >> 5) & 63) * 255 / 63), rgba[2] = (uint8_t)((v & 31) * 255 / 31), rgba[3] = 255;
        break;
    case 1:
    case 2:
        rgba[0] = p[0], rgba[1] = p[1], rgba[2] = p[2], rgba[3] = 255;
        break;
    case 3:  // RGBA4444
        rgba[0] = (uint8_t)((p[0] >> 4) * 17), rgba[1] = (uint8_t)((p[0] & 15) * 17), rgba[2] = (uint8_t)((p[1] >> 4) * 17), rgba[3] = (uint8_t)((p[1] & 15) * 17);
        break;
    case 4:  // RGBA6666
        v = (unsigned)p[0] << 16 | (unsigned)p[1] << 8 | p[2];
        rgba[0] = (uint8_t)(((v >> 18) & 63) * 255 / 63), rgba[1] = (uint8_t)(((v >> 12) & 63) * 255 / 63), rgba[2] = (uint8_t)(((v >> 6) & 63) * 255 / 63), rgba[3] = (uint8_t)((v & 63) * 255 / 63);
        break;
    default:
        rgba[0] = p[0], rgba[1] = p[1], rgba[2] = p[2], rgba[3] = p[3];
    }
}

// Where attribute data is: in the stream (direct), or in the array the CP registers name.
// Advances *stream past what the vertex holds for this attribute.
static const uint8_t *attribute_data(const uint8_t **stream, unsigned kind, unsigned array, unsigned direct_size) {
    static const uint8_t zero[64];
    const uint8_t *p = *stream;
    if (kind == ATTR_DIRECT) {
        *stream += direct_size;
        return p;
    }
    unsigned index = kind == ATTR_INDEX8 ? p[0] : (unsigned)(p[0] << 8 | p[1]);
    *stream += kind == ATTR_INDEX8 ? 1 : 2;
    uint32_t base = 0x80000000u | (gx.cp[0xA0 + array] & 0x03FFFFFFu), stride = gx.cp[0xB0 + array] & 0xFF;
    gx_cache_note_array(array, base + index * stride, direct_size);
    const uint8_t *data = g_ptr(base + index * stride, direct_size);
    return data ? data : zero;
}

// --- Unpacking -------------------------------------------------------------------

void gx_vertex_process(const uint8_t *data, unsigned format, unsigned count, GxVertex *out) {
    Layout l;
    layout_of(format, &l);
    uint32_t matrix_a = gx.cp[0x30], matrix_b = gx.cp[0x40];
    uint8_t defaults[8] = {(uint8_t)(matrix_a & 63)};
    for (int i = 0; i < 4; i++)
        defaults[1 + i] = (uint8_t)((matrix_a >> (6 + 6 * i)) & 63);
    for (int i = 0; i < 3; i++)
        defaults[5 + i] = (uint8_t)((matrix_b >> (6 * i)) & 63);
    // Normals are fixed point with 6 (bytes) or 14 (shorts) fraction bits.
    unsigned normal_shift = l.nrm_format == 1 ? 6 : l.nrm_format == 3 ? 14 : 0;

    for (unsigned n = 0; n < count; n++, out++) {
        const uint8_t *p = data + (size_t)n * l.size;
        memcpy(out->matrix, defaults, sizeof defaults);
        if (l.matrix_index[0])
            out->matrix[0] = *p++ & 63;
        for (int i = 0; i < 8; i++) {
            uint8_t index = l.matrix_index[1 + i] ? (uint8_t)(*p++ & 63) : 0;
            if (l.matrix_index[1 + i] && i < 7)
                out->matrix[1 + i] = index;
        }
        out->position[0] = out->position[1] = out->position[2] = 0;
        out->normal[0] = out->normal[1] = 0, out->normal[2] = 1;
        memset(out->color, 255, sizeof out->color);
        memset(out->texcoord, 0, sizeof out->texcoord);
        if (l.pos) {
            const uint8_t *d = attribute_data(&p, l.pos, ARRAY_POS, component_size[l.pos_format] * l.pos_count);
            for (int k = 0; k < l.pos_count; k++)
                out->position[k] = component(d + k * component_size[l.pos_format], l.pos_format, l.pos_shift);
        }
        if (l.nrm) {
            const uint8_t *d = attribute_data(&p, l.nrm, ARRAY_NRM, component_size[l.nrm_format] * l.nrm_count);
            for (int k = 0; k < 3; k++)
                out->normal[k] = component(d + k * component_size[l.nrm_format], l.nrm_format, normal_shift);
            if (l.nrm > ATTR_DIRECT && l.nrm_index3 && l.nrm_count == 9)
                p += 2 * (l.nrm - 1);
        }
        for (int c = 0; c < 2; c++)
            if (l.clr[c])
                read_color(attribute_data(&p, l.clr[c], ARRAY_CLR0 + (unsigned)c, color_size[l.clr_format[c]]), l.clr_format[c], out->color[c]);
        for (int i = 0; i < 8; i++)
            if (l.tex[i]) {
                const uint8_t *d = attribute_data(&p, l.tex[i], ARRAY_TEX0 + (unsigned)i, component_size[l.tex_format[i]] * l.tex_count[i]);
                for (int k = 0; k < l.tex_count[i]; k++)
                    out->texcoord[i][k] = component(d + k * component_size[l.tex_format[i]], l.tex_format[i], l.tex_shift[i]);
            }
    }
}
