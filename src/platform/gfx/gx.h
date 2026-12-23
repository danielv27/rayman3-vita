// Renderer internals: the graphics state as the command stream sets it, and the steps
// from one primitive to OpenGL calls. See docs/RENDERER.md for the stream's format.
#ifndef R3_GX_H
#define R3_GX_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// The three register sets. Together they are the whole graphics state.
typedef struct {
    uint32_t bp[256];      // rasteriser: combiner stages, textures, blending, depth, copies
    uint32_t cp[256];      // vertex layout and arrays
    uint32_t xf[0x1000];   // transform memory: matrices (0x000), normal matrices (0x400),
                           //   post matrices (0x500), lights (0x600)
    uint32_t xf_reg[0x60]; // transform registers 0x1000..0x105F: channels, texgens, projection, viewport
    // The combiner's four colour registers and four constants share BP 0xE0-0xE7; a bit
    // of the value says which is meant, so they are kept apart here. Order: R, G, B, A.
    int16_t tev_color[4][4], tev_konst[4][4];
    // Palette memory: the guest address each slot was last loaded from.
    uint32_t palette_source[0x400];
} GxState;

extern GxState gx;
// Bumped by every register load: if it has not moved since the last draw, nothing that
// decides how a draw looks has changed.
extern unsigned gx_state_version;

// One vertex as the game sent it, unpacked into one fixed layout. Transform, lighting and
// texture-coordinate generation happen in the vertex shader (gx_shader.c).
typedef struct {
    float position[3];     // model space
    float normal[3];
    uint8_t color[2][4];   // RGBA
    uint8_t matrix[8];     // matrix rows: position, then texture coordinates 0-6
    float texcoord[8][2];
} GxVertex;

// Which parts of transform memory have changed, so shaders reload only those. Bumped by
// every load into the block.
enum { XF_POSITION, XF_NORMAL, XF_POST, XF_LIGHTS, XF_BLOCKS };
extern unsigned gx_xf_generation[XF_BLOCKS];
// Finer: per row of the three matrix memories (64 position rows of 4 floats, 96 normal
// rows of 3, 64 post rows of 4), so only changed rows are sent to the shaders.
extern unsigned gx_row_generation[64 + 96 + 64];
void gx_xf_touch_all(void);

// Vertex attribute numbers, shared by the shaders and the draw calls.
enum { GX_ATTR_POSITION, GX_ATTR_COLOR0, GX_ATTR_COLOR1, GX_ATTR_TEX0, GX_ATTR_NORMAL = 11, GX_ATTR_MATRIX0, GX_ATTR_MATRIX1 };

enum { GX_QUADS = 0x80, GX_TRIANGLES = 0x90, GX_TRIANGLE_STRIP = 0x98, GX_TRIANGLE_FAN = 0xA0,
       GX_LINES = 0xA8, GX_LINE_STRIP = 0xB0, GX_POINTS = 0xB8 };

// gx_vertex.c
unsigned gx_vertex_size(unsigned format);  // bytes of one vertex in the stream, by the CP registers
// Unpacks `count` vertices of the given format.
void gx_vertex_process(const uint8_t *data, unsigned format, unsigned count, GxVertex *out);

// gx_texture.c: the OpenGL texture for texture unit `unit` as the BP registers describe it
// (0 if there is none or its memory is out of range).
unsigned gx_texture_bind(unsigned unit);
void gx_texture_invalidate_all(void);
void gx_texture_forget_bound(void);  // after binding a texture outside gx_texture_bind
void gx_texture_load_palette(void);  // on a palette-load command (BP 0x65)

// gx_shader.c: the program for the current combiner setup; makes it current and sets its uniforms.
bool gx_shader_use(void);
void gx_shader_forget(void);  // after anything else has used OpenGL programs

// gx_stream.c
void gx_stream_frame_shown(void);  // from the renderer, each time the game shows a frame

// gx_cache.c: unpacked display lists kept in vertex buffers on the graphics chip.
bool gx_cache_begin(uint32_t address, const uint8_t *list, uint32_t length);
bool gx_cache_draw_next(void);
void gx_cache_keep(unsigned primitive, const GxVertex *vertices, unsigned count);
void gx_cache_end(void);
void gx_cache_note_array(unsigned array, uint32_t address, uint32_t size);
void gx_cache_stats(unsigned *hits, unsigned *misses);

// gx_draw.c
bool gx_draw_init(bool window);
void gx_draw_buffer(unsigned primitive, unsigned buffer, unsigned first, unsigned count);  // from a vertex buffer
void gx_draw_primitive(unsigned primitive, const GxVertex *vertices, unsigned count);
// Triangles already placed by gx_flat_place: drawn as they are, whatever the position state.
void gx_draw_flat(const GxVertex *vertices, unsigned count);
extern bool gx_flat_draw;  // set while such a draw is prepared: the shader and the viewport follow it

// gx_flat.c: flat 2D draws placed by the CPU.
enum { GX_EFB_WIDTH = 640, GX_EFB_HEIGHT = 528 };  // the picture buffer
bool gx_flat_ok(void);
bool gx_flat_place(GxVertex *vertices, unsigned count);
void gx_draw_copy(uint32_t control);  // a "copy" command: present the frame, or copy to a texture; may clear
void gx_draw_pump(bool pace);
unsigned gx_draw_frames(void);
void gx_draw_clear(void);                 // the whole picture to black, depth to far
bool gx_draw_snapshot(const char *path);  // the picture as it stands, the part the game last showed
void gx_draw_set_screenshot(unsigned frame, const char *path, bool stop);

// Time spent in each part of the renderer, for measuring (r3_gfx_profile).
typedef struct {
    uint64_t vertex_ns, shader_ns, texture_ns, gl_ns, cache_ns, finish_ns, present_ns;
    uint64_t list_hash_ns, array_hash_ns, cpu_ns;  // parts of cache_ns; the CPU's whole time for the frame
    unsigned draws, vertices, texture_uploads;
} GxProfile;
extern GxProfile gx_profile;
extern unsigned gx_shaders_compiled, gx_shaders_loaded;  // programs compiled now, or loaded as kept (Vita)
uint64_t gx_now_ns(void);

static inline float gx_float(uint32_t bits) {
    union { uint32_t u; float f; } v = {bits};
    return v.f;
}

#endif
