// Flat 2D draws placed by the CPU, so that many of them can be drawn at once.
//
// Menus and text are drawn a letter or a panel at a time, each a quad with its own
// position state (a viewport, a projection, a matrix): hundreds of draws of a few
// vertices, and each costs the CPU far more than its pixels cost the graphics chip. For
// such a quad the whole transform is four small matrix products, so it is done here:
// the vertices are moved to where they land in the picture buffer, their colours and
// texture coordinates are worked out, and the draw no longer depends on the position
// state. Consecutive draws that differ only in that state then go out as one
// (gx_stream.c), through a vertex shader that passes everything on (gx_shader.c).
//
// Only what is simple is taken: an orthographic projection, unlit colours, texture
// coordinates from a matrix without projection, no fog. Anything else, and any primitive
// that the viewport or the depth range would have clipped, is left to the usual path,
// which gives the same picture.
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "gl.h"
#include "gx.h"

static const float *row(unsigned memory, unsigned index) {
    return (const float *)&gx.xf[memory + 4 * index];
}

static float dot4(const float *m, float x, float y, float z, float w) {
    return m[0] * x + m[1] * y + m[2] * z + m[3] * w;
}

// Does the current state allow it? (Asked once per state change.)
bool gx_flat_ok(void) {
    static unsigned asked_at = ~0u;
    static bool answer;
    if (asked_at == gx_state_version)
        return answer;
    asked_at = gx_state_version;
    answer = false;
    if (!(gx.xf_reg[0x26] & 1))  // perspective
        return false;
    if ((gx.bp[0xF1] >> 21) & 7)  // fog
        return false;
    unsigned channels = gx.xf_reg[0x09] & 3;
    for (unsigned c = 0; c < channels && c < 2; c++)
        if ((gx.xf_reg[0x0E + c] & 2) || (gx.xf_reg[0x10 + c] & 2))  // lit
            return false;
    unsigned texgens = gx.xf_reg[0x3F] & 0xF;
    if (texgens > 8)
        return false;
    for (unsigned i = 0; i < texgens; i++) {
        uint32_t info = gx.xf_reg[0x40 + i];
        unsigned projection = (info >> 1) & 1, type = (info >> 4) & 7, source = (info >> 7) & 31;
        if (projection || type != 0 || !(source == 0 || (source >= 5 && source <= 12)))
            return false;
    }
    answer = true;
    return true;
}

// Places `count` vertices (whole primitives) as the transform stage would. Returns false,
// leaving them as they were, if a vertex falls outside what its viewport or depth range
// shows (the usual path clips those) or a texture coordinate comes out projective.
bool gx_flat_place(GxVertex *vertices, unsigned count) {
    static GxVertex *placed;
    static unsigned room;
    if (count > room) {
        room = count + 256;
        placed = realloc(placed, room * sizeof *placed);
    }
    // The viewport and depth range, as gx_draw.c hands them to OpenGL (whole pixels).
    float half_w = gx_float(gx.xf_reg[0x1A]), half_h = -gx_float(gx.xf_reg[0x1B]), z_range = gx_float(gx.xf_reg[0x1C]);
    float center_x = gx_float(gx.xf_reg[0x1D]) - 342.0f, center_y = gx_float(gx.xf_reg[0x1E]) - 342.0f, far_z = gx_float(gx.xf_reg[0x1F]);
    float left = center_x - half_w, top = center_y - half_h;
    float view_x = (float)(GLint)(left + 0.5f), view_y = (float)(GLint)(GX_EFB_HEIGHT - (top + 2 * half_h) + 0.5f);
    float view_w = (float)(GLsizei)(2 * half_w + 0.5f), view_h = (float)(GLsizei)(2 * half_h + 0.5f);
    float near_depth = (far_z - z_range) / 16777215.0f, far_depth = far_z / 16777215.0f;
    float p[6];
    for (int i = 0; i < 6; i++)
        p[i] = gx_float(gx.xf_reg[0x20 + i]);
    unsigned channels = gx.xf_reg[0x09] & 3, texgens = gx.xf_reg[0x3F] & 0xF;
    bool dual = gx.xf_reg[0x12] & 1;

    for (unsigned n = 0; n < count; n++) {
        const GxVertex *in = &vertices[n];
        GxVertex *out = &placed[n];
        *out = *in;
        float x = in->position[0], y = in->position[1], z = in->position[2];
        unsigned pm = in->matrix[0];
        float eye_x = dot4(row(0, pm), x, y, z, 1), eye_y = dot4(row(0, pm + 1), x, y, z, 1), eye_z = dot4(row(0, pm + 2), x, y, z, 1);
        // Orthographic clip coordinates (w = 1), depth from -1 (near) to 0 (far) as the
        // GameCube has it; OpenGL's runs from -1 to 1.
        float clip_x = p[0] * eye_x + p[1], clip_y = p[2] * eye_y + p[3], clip_z = 2.0f * (p[4] * eye_z + p[5]) + 1.0f;
        if (!(clip_x >= -1 && clip_x <= 1 && clip_y >= -1 && clip_y <= 1 && clip_z >= -1 && clip_z <= 1))
            return false;
        float pixel_x = view_x + view_w * (clip_x + 1) * 0.5f, pixel_y = view_y + view_h * (clip_y + 1) * 0.5f;
        float depth = near_depth + (far_depth - near_depth) * (clip_z + 1) * 0.5f;
        out->position[0] = 2.0f * pixel_x / GX_EFB_WIDTH - 1.0f;
        out->position[1] = 2.0f * pixel_y / GX_EFB_HEIGHT - 1.0f;
        out->position[2] = 2.0f * depth - 1.0f;

        // Colour channels: the vertex's colour or the material register, unlit.
        for (unsigned c = 0; c < channels && c < 2; c++) {
            uint32_t material = gx.xf_reg[0x0C + c];
            if (!(gx.xf_reg[0x0E + c] & 1))
                out->color[c][0] = (uint8_t)(material >> 24), out->color[c][1] = (uint8_t)(material >> 16), out->color[c][2] = (uint8_t)(material >> 8);
            if (!(gx.xf_reg[0x10 + c] & 1))
                out->color[c][3] = (uint8_t)material;
        }

        // Texture coordinates: a source through a matrix, then through the second ("post") one.
        for (unsigned i = 0; i < texgens; i++) {
            uint32_t info = gx.xf_reg[0x40 + i];
            unsigned input_form = (info >> 2) & 1, source = (info >> 7) & 31;
            float s = 0, t = 0, r = 1;
            if (source == 0)
                s = x, t = y, r = z;
            else
                s = in->texcoord[source - 5][0], t = in->texcoord[source - 5][1];
            if (!input_form)
                r = 1;
            unsigned tm = in->matrix[i < 7 ? 1 + i : 7];
            float u = dot4(row(0, tm), s, t, r, 1), v = dot4(row(0, tm + 1), s, t, r, 1), q = 1;
            if (dual) {
                uint32_t post = gx.xf_reg[0x50 + i];
                unsigned index = post & 63;
                float a = u, b = v, c = q;
                if (post & 0x100) {
                    float length = sqrtf(a * a + b * b + c * c);
                    a /= length, b /= length, c /= length;
                }
                u = dot4(row(0x500, index), a, b, c, 1), v = dot4(row(0x500, index + 1), a, b, c, 1), q = dot4(row(0x500, index + 2), a, b, c, 1);
            }
            if (q != 1.0f)
                return false;
            out->texcoord[i][0] = u, out->texcoord[i][1] = v;
        }
        memset(out->matrix, 0, sizeof out->matrix);
    }
    memcpy(vertices, placed, count * sizeof *vertices);
    return true;
}
