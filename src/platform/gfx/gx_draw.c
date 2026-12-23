// Drawing: the picture buffer, the per-draw state (viewport, scissor, depth, blending,
// culling), primitives, and the end of a frame.
//
// The game draws into a 640x528 buffer (the "EFB") and ends a frame by copying it to the
// display. Here the buffer is an OpenGL framebuffer object; the copy presents it. There
// are two, and drawing moves from one to the other when a pass has to read the picture
// it writes (keep_top_alpha_bit).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gl.h"
#include "gx.h"
#include "runtime/runtime.h"
#include "window.h"

enum { EFB_WIDTH = GX_EFB_WIDTH, EFB_HEIGHT = GX_EFB_HEIGHT };

static bool visible;
static GLuint framebuffer[2], color_texture[2], vertex_buffer, present_program, top_bit_program;
static unsigned target;  // the picture buffer being drawn into
static unsigned frames_presented;
static unsigned screenshot_frame;
static const char *screenshot_path;
static bool screenshot_stops, screenshot_taken;
static uint16_t *quad_indices;
static unsigned quad_room;

// --- Setup -----------------------------------------------------------------------

static GLuint simple_program(const char *vertex, const char *fragment) {
    GLuint program = glCreateProgram();
    const char *sources[2] = {vertex, fragment};
    GLenum types[2] = {GL_VERTEX_SHADER, GL_FRAGMENT_SHADER};
    for (int i = 0; i < 2; i++) {
        GLuint shader = glCreateShader(types[i]);
        glShaderSource(shader, 1, &sources[i], NULL);
        glCompileShader(shader);
        glAttachShader(program, shader);
    }
    glBindAttribLocation(program, 0, "a_position");
    glLinkProgram(program);
    return program;
}

bool gx_draw_init(bool show_window) {
    visible = show_window;
    if (!gfx_window_open(show_window, EFB_WIDTH, 480))
        return false;

    for (int b = 1; b >= 0; b--) {  // the first is left bound
        glGenTextures(1, &color_texture[b]);
        glBindTexture(GL_TEXTURE_2D, color_texture[b]);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, EFB_WIDTH, EFB_HEIGHT, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        GLuint depth;
        glGenRenderbuffers(1, &depth);
        glBindRenderbuffer(GL_RENDERBUFFER, depth);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, EFB_WIDTH, EFB_HEIGHT);
        glGenFramebuffers(1, &framebuffer[b]);
        glBindFramebuffer(GL_FRAMEBUFFER, framebuffer[b]);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, color_texture[b], 0);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depth);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
            r3_log("gfx: the picture buffer could not be made");
            return false;
        }
        glClearColor(0, 0, 0, 0);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    }
    glGenBuffers(1, &vertex_buffer);
    // Front faces are clockwise on the GameCube.
    glFrontFace(GL_CW);
    present_program = simple_program(
        "#version 120\nattribute vec2 a_position;\nuniform vec4 u_rect;\nvarying vec2 v_uv;\n"
        "void main() { v_uv = u_rect.xy + (a_position * 0.5 + 0.5) * u_rect.zw; gl_Position = vec4(a_position, 0.0, 1.0); }\n",
        "#version 120\nuniform sampler2D u_picture;\nvarying vec2 v_uv;\nvoid main() { gl_FragColor = vec4(texture2D(u_picture, v_uv).rgb, 1.0); }\n");
    // The picture again with, inside u_box, only the top bit of alpha kept (keep_top_alpha_bit).
    top_bit_program = simple_program(
        "#version 120\nattribute vec2 a_position;\nvarying vec2 v_uv;\n"
        "void main() { v_uv = a_position * 0.5 + 0.5; gl_Position = vec4(a_position, 0.0, 1.0); }\n",
        "#version 120\nuniform sampler2D u_picture;\nuniform vec4 u_box;\nvarying vec2 v_uv;\n"
        "void main() {\n"
        "    vec4 c = texture2D(u_picture, v_uv);\n"
        "    float inside = step(u_box.x, v_uv.x) * step(v_uv.x, u_box.z) * step(u_box.y, v_uv.y) * step(v_uv.y, u_box.w);\n"
        "    gl_FragColor = vec4(c.rgb, mix(c.a, step(0.5, c.a) * (128.0 / 255.0), inside));\n"
        "}\n");
    r3_log("gfx: OpenGL %s, %s", (const char *)glGetString(GL_VERSION), show_window ? "window" : "off-screen");
    return true;
}

// --- Per-draw state --------------------------------------------------------------

// OpenGL state is set again only when the registers it comes from have changed, or after
// something else (presenting, clearing) has changed it.
static bool gl_state_dirty = true;
static GLuint attributes_buffer;  // the vertex buffer the attribute layout was last set for

static void apply_state(void) {
    static uint32_t last[12];
    uint32_t now[12] = {gx.xf_reg[0x1A], gx.xf_reg[0x1B], gx.xf_reg[0x1C], gx.xf_reg[0x1D], gx.xf_reg[0x1E], gx.xf_reg[0x1F],
                        gx.bp[0x20], gx.bp[0x21], gx.bp[0x00] & 0xC000, gx.bp[0x40], gx.bp[0x41], gx_flat_draw};
    if (!gl_state_dirty && !memcmp(now, last, sizeof now))
        return;
    memcpy(last, now, sizeof now);
    gl_state_dirty = false;
    // Viewport: half-width, negative half-height, depth range, centre (+342), far depth.
    float half_w = gx_float(gx.xf_reg[0x1A]), half_h = -gx_float(gx.xf_reg[0x1B]), z_range = gx_float(gx.xf_reg[0x1C]);
    float center_x = gx_float(gx.xf_reg[0x1D]) - 342.0f, center_y = gx_float(gx.xf_reg[0x1E]) - 342.0f, far_z = gx_float(gx.xf_reg[0x1F]);
    float left = center_x - half_w, top = center_y - half_h;
    if (gx_flat_draw) {  // already placed in the picture buffer (gx_flat.c)
        glViewport(0, 0, EFB_WIDTH, EFB_HEIGHT);
        glDepthRange(0.0, 1.0);
    } else {
        glViewport((GLint)(left + 0.5f), (GLint)(EFB_HEIGHT - (top + 2 * half_h) + 0.5f), (GLsizei)(2 * half_w + 0.5f), (GLsizei)(2 * half_h + 0.5f));
        glDepthRange((far_z - z_range) / 16777215.0, far_z / 16777215.0);
    }

    // Scissor: top-left and bottom-right corners, inclusive, +342.
    int s_top = (int)(gx.bp[0x20] & 0x7FF) - 342, s_left = (int)((gx.bp[0x20] >> 12) & 0x7FF) - 342;
    int s_bottom = (int)(gx.bp[0x21] & 0x7FF) - 342, s_right = (int)((gx.bp[0x21] >> 12) & 0x7FF) - 342;
    glEnable(GL_SCISSOR_TEST);
    glScissor(s_left, EFB_HEIGHT - (s_bottom + 1), s_right - s_left + 1, s_bottom - s_top + 1);

    // Culling: 0 none, 1 back, 2 front, 3 everything.
    unsigned cull = (gx.bp[0x00] >> 14) & 3;
    if (cull == 0) {
        glDisable(GL_CULL_FACE);
    } else {
        glEnable(GL_CULL_FACE);
        glCullFace(cull == 1 ? GL_BACK : cull == 2 ? GL_FRONT : GL_FRONT_AND_BACK);
    }

    // Depth: enable, comparison, write.
    uint32_t z = gx.bp[0x40];
    if (z & 1) {
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_NEVER + ((z >> 1) & 7));
        glDepthMask((z >> 4) & 1);
    } else {
        glDisable(GL_DEPTH_TEST);
        glDepthMask(GL_FALSE);
    }

    // Blending.
    uint32_t blend = gx.bp[0x41];
    static const GLenum source[8] = {GL_ZERO, GL_ONE, GL_DST_COLOR, GL_ONE_MINUS_DST_COLOR, GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_DST_ALPHA, GL_ONE_MINUS_DST_ALPHA};
    static const GLenum destination[8] = {GL_ZERO, GL_ONE, GL_SRC_COLOR, GL_ONE_MINUS_SRC_COLOR, GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_DST_ALPHA, GL_ONE_MINUS_DST_ALPHA};
    if (blend & 0x800) {  // subtract: destination minus source
        glEnable(GL_BLEND);
        glBlendEquation(GL_FUNC_REVERSE_SUBTRACT);
        glBlendFunc(GL_ONE, GL_ONE);
    } else if (blend & 1) {
        glEnable(GL_BLEND);
        glBlendEquation(GL_FUNC_ADD);
        glBlendFunc(source[(blend >> 8) & 7], destination[(blend >> 5) & 7]);
    } else {
        glDisable(GL_BLEND);
    }
    // Without blending, a bitwise operation between the new and the stored pixel can be
    // on. The game uses it at the end of every frame: it keeps only the top bit of the
    // stored alpha (AND with 0x80), then darkens the pixels that have it (shadows).
    // OpenGL ES and vitaGL have no such operation; on the Vita this pass needs another
    // way (docs/RENDERER.md).
#ifndef R3_GL_NO_LOGIC_OP
    if (!(blend & 1) && (blend & 2)) {
        glEnable(GL_COLOR_LOGIC_OP);
        glLogicOp(GL_CLEAR + ((blend >> 12) & 15));
    } else {
        glDisable(GL_COLOR_LOGIC_OP);
    }
#endif
    GLboolean rgb = (blend >> 3) & 1, alpha = (blend >> 4) & 1;
    glColorMask(rgb, rgb, rgb, alpha);
}

// The game ends a frame's scene with a full-screen quad drawn with a bitwise AND instead of
// blending, alpha only, its alpha 0x80: every pixel keeps only the top bit of its stored
// alpha. (Shadows were marked there while the scene was drawn; the next quad darkens the
// marked pixels.) OpenGL ES and vitaGL have no bitwise operation, and a shader cannot
// read the pixel it writes, so the picture is drawn once more into the other picture
// buffer with that change made, and drawing goes on there. One way for the Mac and the
// Vita. The other buffer starts with an empty depth buffer: what is drawn after this pass
// is not hidden by the scene (in the frames looked at, flat pictures and text, which do
// not ask for it).
static void keep_top_alpha_bit(const float quad[4]) {
    static bool told;
    if (!told)
        r3_log("gfx: the frame's bitwise pass (the top bit of alpha, for shadows) is drawn through the second picture buffer");
    told = true;
    unsigned from = target;
    target ^= 1;
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer[target]);
    glViewport(0, 0, EFB_WIDTH, EFB_HEIGHT);
    gl_state_dirty = true, attributes_buffer = 0;
    gx_shader_forget();
    glDisable(GL_SCISSOR_TEST), glDisable(GL_DEPTH_TEST), glDisable(GL_BLEND), glDisable(GL_CULL_FACE);
#ifndef R3_GL_NO_LOGIC_OP
    glDisable(GL_COLOR_LOGIC_OP);
#endif
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDepthMask(GL_TRUE);
    glClearDepth(1.0);
    glClear(GL_DEPTH_BUFFER_BIT);
    glUseProgram(top_bit_program);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, color_texture[from]);
    glUniform1i(glGetUniformLocation(top_bit_program, "u_picture"), 0);
    // The game's scissor: corners inclusive, +342.
    int s_top = (int)(gx.bp[0x20] & 0x7FF) - 342, s_left = (int)((gx.bp[0x20] >> 12) & 0x7FF) - 342;
    int s_bottom = (int)(gx.bp[0x21] & 0x7FF) - 342, s_right = (int)((gx.bp[0x21] >> 12) & 0x7FF) - 342;
    float box[4] = {(float)s_left / EFB_WIDTH, (float)(EFB_HEIGHT - (s_bottom + 1)) / EFB_HEIGHT, (float)(s_right + 1) / EFB_WIDTH,
                    (float)(EFB_HEIGHT - s_top) / EFB_HEIGHT};
    for (int k = 0; k < 2; k++) {  // the part of the quad inside the scissor
        box[k] = quad[k] > box[k] ? quad[k] : box[k];
        box[k + 2] = quad[k + 2] < box[k + 2] ? quad[k + 2] : box[k + 2];
    }
    glUniform4f(glGetUniformLocation(top_bit_program, "u_box"), box[0], box[1], box[2], box[3]);
    static const float corners[8] = {-1, -1, 1, -1, -1, 1, 1, 1};
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    for (unsigned i = 1; i <= GX_ATTR_MATRIX1; i++)
        glDisableVertexAttribArray(i);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, corners);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    gx_texture_forget_bound();  // unit 0 holds the other picture buffer now
}

// True for the quad described above: flat, a rectangle with its sides along the picture's,
// every alpha 0x80. Gives the rectangle in the picture, each coordinate from 0 to 1.
static bool is_top_alpha_bit_quad(const GxVertex *vertices, unsigned count, float box[4]) {
    uint32_t mode = gx.bp[0x41];
    if (((mode >> 12) & 15) != 1 || ((mode >> 3) & 1) || !((mode >> 4) & 1) || !gx_flat_draw || !vertices || count != 6)
        return false;
    float low[2] = {2, 2}, high[2] = {-2, -2};
    for (unsigned i = 0; i < count; i++) {
        if (vertices[i].color[0][3] != 0x80)
            return false;
        for (int k = 0; k < 2; k++) {
            low[k] = vertices[i].position[k] < low[k] ? vertices[i].position[k] : low[k];
            high[k] = vertices[i].position[k] > high[k] ? vertices[i].position[k] : high[k];
        }
    }
    for (unsigned i = 0; i < count; i++)  // every corner of the two triangles is a corner of the rectangle
        for (int k = 0; k < 2; k++)
            if (vertices[i].position[k] != low[k] && vertices[i].position[k] != high[k])
                return false;
    box[0] = low[0] * 0.5f + 0.5f, box[1] = low[1] * 0.5f + 0.5f, box[2] = high[0] * 0.5f + 0.5f, box[3] = high[1] * 0.5f + 0.5f;
    return true;
}

// Shader, state and vertex layout for one draw; false if it is to be skipped. Vertices
// are read from the bound array buffer, or from `vertices` when it is not NULL.
static unsigned draw_limit, frame_draws;  // r3_gfx_set_draw_limit

void r3_gfx_set_draw_limit(unsigned draws) { draw_limit = draws; }

static bool prepare(const GxVertex *vertices, unsigned count, GLuint buffer) {
    // Counted before anything is left out, so a draw has the same number on every platform.
    if (draw_limit && frame_draws++ >= draw_limit)
        return false;
    if (!(gx.bp[0x41] & 1) && (gx.bp[0x41] & 2)) {  // a bitwise operation instead of blending
        float quad[4];
        if (is_top_alpha_bit_quad(vertices, count, quad)) {
            keep_top_alpha_bit(quad);
            return false;
        }
#ifdef R3_GL_NO_LOGIC_OP
        static bool told;
        if (!told)
            r3_log("gfx: a bitwise operation this renderer does not do without OpenGL's (mode %06X, %u vertices, flat %d, "
                   "first corner %.4f %.4f, alpha %02X); the draw is left out", gx.bp[0x41], count, gx_flat_draw,
                   vertices ? vertices[0].position[0] : 0.0f, vertices ? vertices[0].position[1] : 0.0f, vertices ? vertices[0].color[0][3] : 0);
        told = true;
        return false;
#endif
    }
    if (!count)
        return false;
    uint64_t t0 = gx_now_ns();
    if (!gx_shader_use())
        return false;
    gx_profile.shader_ns += gx_now_ns() - t0;
    gx_profile.draws++;
    apply_state();
    if (vertices) {
        glBindBuffer(GL_ARRAY_BUFFER, vertex_buffer);
        glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(count * sizeof *vertices), vertices, GL_STREAM_DRAW);
        attributes_buffer = 0;  // new data: the layout is set again below
    } else {
        if (buffer == attributes_buffer)
            return true;  // a cached buffer, with its layout already set
        glBindBuffer(GL_ARRAY_BUFFER, buffer);
        attributes_buffer = buffer;
    }
    GLsizei stride = sizeof(GxVertex);
    glEnableVertexAttribArray(GX_ATTR_POSITION);
    glVertexAttribPointer(GX_ATTR_POSITION, 3, GL_FLOAT, GL_FALSE, stride, (void *)offsetof(GxVertex, position));
    glEnableVertexAttribArray(GX_ATTR_NORMAL);
    glVertexAttribPointer(GX_ATTR_NORMAL, 3, GL_FLOAT, GL_FALSE, stride, (void *)offsetof(GxVertex, normal));
    for (unsigned c = 0; c < 2; c++) {
        glEnableVertexAttribArray(GX_ATTR_COLOR0 + c);
        glVertexAttribPointer(GX_ATTR_COLOR0 + c, 4, GL_UNSIGNED_BYTE, GL_TRUE, stride, (void *)(offsetof(GxVertex, color) + 4 * c));
    }
    for (unsigned m = 0; m < 2; m++) {
        glEnableVertexAttribArray(GX_ATTR_MATRIX0 + m);
        // Normalised (0..1; the shader multiplies by 255 and rounds): this form is checked to
        // arrive as the same numbers on the Mac and on the Vita (tools/vita/drawdiff.py).
        glVertexAttribPointer(GX_ATTR_MATRIX0 + m, 4, GL_UNSIGNED_BYTE, GL_TRUE, stride, (void *)(offsetof(GxVertex, matrix) + 4 * m));
    }
    for (unsigned i = 0; i < 8; i++) {
        glEnableVertexAttribArray(GX_ATTR_TEX0 + i);
        glVertexAttribPointer(GX_ATTR_TEX0 + i, 2, GL_FLOAT, GL_FALSE, stride, (void *)(offsetof(GxVertex, texcoord) + 8 * i));
    }
    return true;
}

bool gx_flat_draw;

void gx_draw_flat(const GxVertex *vertices, unsigned count) {
    gx_flat_draw = true;
    gx_draw_primitive(GX_TRIANGLES, vertices, count);
    gx_flat_draw = false;
}

void gx_draw_primitive(unsigned primitive, const GxVertex *vertices, unsigned count) {
    uint64_t t1 = gx_now_ns();
    if (!prepare(vertices, count, 0))
        return;
    switch (primitive) {
    case GX_QUADS: {  // as two triangles each; OpenGL ES has no quads
        unsigned quads = count / 4;
        if (quads * 6 > quad_room) {
            quad_room = quads * 6 + 600;
            quad_indices = realloc(quad_indices, quad_room * sizeof *quad_indices);
        }
        for (unsigned q = 0; q < quads; q++) {
            uint16_t *ix = quad_indices + 6 * q, v = (uint16_t)(4 * q);
            ix[0] = v, ix[1] = (uint16_t)(v + 1), ix[2] = (uint16_t)(v + 2), ix[3] = v, ix[4] = (uint16_t)(v + 2), ix[5] = (uint16_t)(v + 3);
        }
        glDrawElements(GL_TRIANGLES, (GLsizei)(quads * 6), GL_UNSIGNED_SHORT, quad_indices);
        break;
    }
    case GX_TRIANGLES: glDrawArrays(GL_TRIANGLES, 0, (GLsizei)count); break;
    case GX_TRIANGLE_STRIP: glDrawArrays(GL_TRIANGLE_STRIP, 0, (GLsizei)count); break;
    case GX_TRIANGLE_FAN: glDrawArrays(GL_TRIANGLE_FAN, 0, (GLsizei)count); break;
    case GX_LINES: glDrawArrays(GL_LINES, 0, (GLsizei)count); break;
    case GX_LINE_STRIP: glDrawArrays(GL_LINE_STRIP, 0, (GLsizei)count); break;
    default: glDrawArrays(GL_POINTS, 0, (GLsizei)count); break;
    }
    gx_profile.gl_ns += gx_now_ns() - t1;
}

void gx_draw_buffer(unsigned primitive, unsigned buffer, unsigned first, unsigned count) {
    uint64_t t1 = gx_now_ns();
    if (!prepare(NULL, count, buffer))
        return;
    static const GLenum modes[8] = {GL_TRIANGLES, GL_TRIANGLES, GL_TRIANGLES, GL_TRIANGLE_STRIP,
                                    GL_TRIANGLE_FAN, GL_LINES, GL_LINE_STRIP, GL_POINTS};
    glDrawArrays(modes[(primitive >> 3) & 7], (GLint)first, (GLsizei)count);
    gx_profile.gl_ns += gx_now_ns() - t1;
}

uint64_t gx_now_ns(void) { return gfx_window_ticks_ns(); }

// --- End of frame ----------------------------------------------------------------

// Writes the given part of the picture buffer as a 24-bit BMP (rows bottom-up, as OpenGL has them).
static bool write_bmp(const char *path, int x, int y, int width, int height) {
    uint8_t *pixels = malloc((size_t)width * (size_t)height * 4);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(x, y, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    FILE *f = fopen(path, "wb");
    if (!f) {
        free(pixels);
        return false;
    }
    unsigned row = ((unsigned)width * 3 + 3) & ~3u, size = 54 + row * (unsigned)height;
    uint8_t header[54] = {'B', 'M', (uint8_t)size, (uint8_t)(size >> 8), (uint8_t)(size >> 16), (uint8_t)(size >> 24), 0, 0, 0, 0, 54, 0, 0, 0,
                          40, 0, 0, 0, (uint8_t)width, (uint8_t)(width >> 8), 0, 0, (uint8_t)height, (uint8_t)(height >> 8), 0, 0, 1, 0, 24, 0};
    fwrite(header, 1, sizeof header, f);
    uint8_t *line = calloc(1, row);
    for (int r = 0; r < height; r++) {
        for (int c = 0; c < width; c++) {  // BMP wants blue first
            const uint8_t *p = pixels + 4 * ((size_t)r * (size_t)width + (size_t)c);
            line[3 * c] = p[2], line[3 * c + 1] = p[1], line[3 * c + 2] = p[0];
        }
        fwrite(line, 1, row, f);
    }
    free(line);
    free(pixels);
    return fclose(f) == 0;
}

void gx_draw_copy(uint32_t control) {
    uint64_t started = gx_now_ns();
    // The rectangle of the picture buffer the copy takes: left/top, then width-1/height-1.
    int left = (int)(gx.bp[0x49] & 0x3FF), top = (int)((gx.bp[0x49] >> 10) & 0x3FF);
    int width = (int)(gx.bp[0x4A] & 0x3FF) + 1, height = (int)((gx.bp[0x4A] >> 10) & 0x3FF) + 1;
    bool to_display = control & 0x4000, clear = control & 0x800;
    if (to_display) {
        frames_presented++;
        frame_draws = 0;
        gx_stream_frame_shown();
        if (screenshot_path && *screenshot_path && !screenshot_taken && r3_frames() >= screenshot_frame) {
            screenshot_taken = true;
            if (write_bmp(screenshot_path, left, EFB_HEIGHT - top - height, width, height))
                r3_log("gfx: wrote %s (%dx%d, presented frame %u)", screenshot_path, width, height, frames_presented);
            if (screenshot_stops)
                r3_stop("screenshot written");
        }
        if (visible) {
            int w, h;
            gfx_window_size(&w, &h);
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            glViewport(0, 0, w, h);
            gl_state_dirty = true, attributes_buffer = 0;
            gx_shader_forget();
            glDisable(GL_SCISSOR_TEST), glDisable(GL_DEPTH_TEST), glDisable(GL_BLEND), glDisable(GL_CULL_FACE);
#ifndef R3_GL_NO_LOGIC_OP
            glDisable(GL_COLOR_LOGIC_OP);
#endif
            glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
            glUseProgram(present_program);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, color_texture[target]);
            glUniform1i(glGetUniformLocation(present_program, "u_picture"), 0);
            glUniform4f(glGetUniformLocation(present_program, "u_rect"), (float)left / EFB_WIDTH, (float)(EFB_HEIGHT - top - height) / EFB_HEIGHT,
                        (float)width / EFB_WIDTH, (float)height / EFB_HEIGHT);
            static const float corners[8] = {-1, -1, 1, -1, -1, 1, 1, 1};
            glBindBuffer(GL_ARRAY_BUFFER, 0);
            for (unsigned i = 1; i <= GX_ATTR_MATRIX1; i++)
                glDisableVertexAttribArray(i);
            glEnableVertexAttribArray(0);
            glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, corners);
            glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
            gfx_window_swap();
            glBindFramebuffer(GL_FRAMEBUFFER, framebuffer[target]);
            // The picture buffer is bound as a texture now. The texture cache must not go on
            // believing that the game's last texture is: the next draw would sample the
            // buffer it draws into, and every frame after the first shown came out black.
            gx_texture_forget_bound();
        }
    } else {
        static bool told;
        if (!told)
            r3_log("gfx: the game copies the picture into a texture (reflections and such); not drawn yet");
        told = true;
    }
    if (clear) {  // to the clear colour (alpha/red, then green/blue) and depth
        gl_state_dirty = true;
        uint32_t ar = gx.bp[0x4F], gb = gx.bp[0x50], z = gx.bp[0x51];
        glDisable(GL_SCISSOR_TEST);
#ifndef R3_GL_NO_LOGIC_OP
        glDisable(GL_COLOR_LOGIC_OP);
#endif
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        glDepthMask(GL_TRUE);
        glClearColor((ar & 0xFF) / 255.0f, ((gb >> 8) & 0xFF) / 255.0f, (gb & 0xFF) / 255.0f, ((ar >> 8) & 0xFF) / 255.0f);
        glClearDepth((z & 0xFFFFFF) / 16777215.0);
        glScissor(left, EFB_HEIGHT - top - height, width, height);
        glEnable(GL_SCISSOR_TEST);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    }
    gx_profile.present_ns += gx_now_ns() - started;
}

void gx_draw_clear(void) {
    gl_state_dirty = true;
    glDisable(GL_SCISSOR_TEST);
#ifndef R3_GL_NO_LOGIC_OP
    glDisable(GL_COLOR_LOGIC_OP);
#endif
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDepthMask(GL_TRUE);
    // Alpha 0, as the game's own clear leaves it: stored alpha marks shadowed pixels.
    glClearColor(0, 0, 0, 0);
    glClearDepth(1.0);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

bool gx_draw_snapshot(const char *path) {
    int left = (int)(gx.bp[0x49] & 0x3FF), top = (int)((gx.bp[0x49] >> 10) & 0x3FF);
    int width = (int)(gx.bp[0x4A] & 0x3FF) + 1, height = (int)((gx.bp[0x4A] >> 10) & 0x3FF) + 1;
    glFinish();
    return write_bmp(path, left, EFB_HEIGHT - top - height, width, height);
}

void gx_draw_pump(bool pace) {
    gfx_window_events(visible);
    if (visible && pace) {  // one call per video frame: hold it to 59.94 Hz
        static uint64_t next;
        uint64_t now = gfx_window_ticks_ns();
        if (next > now)
            gfx_window_sleep_ns(next - now);
        next = (next > now ? next : now) + 16683333;
    }
}

unsigned gx_draw_frames(void) { return frames_presented; }

void gx_draw_set_screenshot(unsigned frame, const char *path, bool stop) {
    screenshot_frame = frame, screenshot_path = path, screenshot_stops = stop;
    screenshot_taken = false;
}
