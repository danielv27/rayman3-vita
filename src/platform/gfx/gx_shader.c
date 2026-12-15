// Materials: the GameCube's texture combiner as generated shaders.
//
// The combiner ("TEV") runs up to 16 stages. Each stage computes, for colour and for
// alpha separately,
//     result = (d +/- mix(a, b, c) + bias) * scale
// where a, b, c, d are picked from: the previous stage's result, three colour registers,
// a texture sample, the lit vertex colour, a constant, zero, one, a half. An alpha test
// follows. One fragment shader is generated per distinct setup and kept.
//
// Colours are 0..1 floats here. The hardware works in integers with wider intermediate
// range; exact rounding is a later refinement, against Dolphin's pictures.
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gl.h"
#include "gx.h"
#include "runtime/runtime.h"

enum { MAX_STAGES = 16 };

// Everything that changes the shader's text.
typedef struct {
    uint8_t stages;
    uint32_t color_env[MAX_STAGES], alpha_env[MAX_STAGES];
    uint16_t order[MAX_STAGES];    // texture map, coordinate, enable, colour channel
    uint16_t konst[MAX_STAGES];    // constant selection: colour (5 bits), alpha (5 bits)
    uint8_t swap[4];               // four swap tables: two bits per output channel, r g b a
    uint8_t alpha_test;            // compare 0, compare 1, logic
    uint8_t fog;                   // fog curve (0 = none) and, in bit 3, orthographic projection
    // The vertex side: colour channels and texture-coordinate generation.
    uint8_t channels, texgens, dual;
    uint32_t channel_control[4];   // colour 0, colour 1, alpha 0, alpha 1 (XF 0x100E-0x1011)
    uint32_t texgen[8], post[8];   // XF 0x1040.., 0x1050..
    uint32_t flat;                 // vertices placed by the CPU (gx_flat.c): the vertex shader passes them on
} Key;

// An array of vec4 in a program: where it is, and how many elements the program kept.
// A compiler may keep fewer than the text declares (only up to the last one used), and
// vitaGL writes what it is given without checking, so no more than `size` are ever set.
typedef struct {
    GLint location;
    GLsizei size;
} Array;

typedef struct {
    Key key;
    uint32_t key_hash;
    GLuint program;
    GLint alpha_ref, fog, fog_color, depth, samplers[8];
    Array projection, colors, konsts, matrices, normals, posts, lights, light_colors, material, ambient;
    unsigned seen[XF_BLOCKS];  // generations of transform memory last loaded into this program
    unsigned seen_row[64 + 96 + 64];  // u_matrix, u_normal, u_post: the generation of each row as last set
    float last_small[72];      // the small uniforms as last set, to skip unchanged ones
} Program;

static uint32_t key_hash(const Key *key) {
    const uint8_t *p = (const uint8_t *)key;
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < sizeof *key; i++)
        h = (h ^ p[i]) * 16777619u;
    return h;
}

static Program *programs;
static unsigned program_count, program_room;

static void current_key(Key *key) {
    memset(key, 0, sizeof *key);
    key->stages = (uint8_t)(((gx.bp[0x00] >> 10) & 0xF) + 1);
    for (unsigned n = 0; n < key->stages; n++) {
        key->color_env[n] = gx.bp[0xC0 + 2 * n] & 0xFFFFFF;
        key->alpha_env[n] = gx.bp[0xC1 + 2 * n] & 0xFFFFFF;
        key->order[n] = (uint16_t)((gx.bp[0x28 + n / 2] >> (12 * (n & 1))) & 0x3FF);
        key->konst[n] = (uint16_t)((gx.bp[0xF6 + n / 2] >> (4 + 10 * (n & 1))) & 0x3FF);
    }
    for (unsigned i = 0; i < 4; i++)
        key->swap[i] = (uint8_t)((gx.bp[0xF6 + 2 * i] & 0xF) | ((gx.bp[0xF7 + 2 * i] & 0xF) << 4));
    key->alpha_test = (uint8_t)((gx.bp[0xF3] >> 16) & 0xFF);
    key->fog = (uint8_t)(((gx.bp[0xF1] >> 21) & 7) | (((gx.bp[0xF1] >> 20) & 1) << 3));
    key->channels = (uint8_t)(gx.xf_reg[0x09] & 3);
    key->texgens = (uint8_t)(gx.xf_reg[0x3F] & 0xF);
    if (key->texgens > 8)
        key->texgens = 8;
    key->dual = (uint8_t)(gx.xf_reg[0x12] & 1);
    // Controls are stored colour 0, colour 1, alpha 0, alpha 1; a channel is a colour with
    // its alpha, so channel n owns entries n and 2 + n.
    for (unsigned c = 0; c < 4; c++)
        key->channel_control[c] = (c & 1) < key->channels ? gx.xf_reg[0x0E + c] & 0x7FFF : 0;
    for (unsigned i = 0; i < key->texgens; i++) {
        key->texgen[i] = gx.xf_reg[0x40 + i] & 0x3FFFF;
        key->post[i] = key->dual ? gx.xf_reg[0x50 + i] & 0x13F : 0;
    }
    if (gx_flat_draw) {  // none of the transform state reaches the shader
        key->flat = 1, key->dual = 0;
        memset(key->channel_control, 0, sizeof key->channel_control);
        memset(key->texgen, 0, sizeof key->texgen);
        memset(key->post, 0, sizeof key->post);
    }
}

// --- Shader text -----------------------------------------------------------------

typedef struct {
    char *text;
    size_t length, room;
} Text;

static void emit(Text *t, const char *format, ...) {
    va_list args;
    for (;;) {
        va_start(args, format);
        int n = vsnprintf(t->text + t->length, t->room - t->length, format, args);
        va_end(args);
        if ((size_t)n < t->room - t->length) {
            t->length += (size_t)n;
            return;
        }
        t->room = t->room * 2 + 1024;
        t->text = realloc(t->text, t->room);
    }
}

static const char *const color_inputs[16] = {"prev.rgb", "prev.aaa", "c0.rgb", "c0.aaa", "c1.rgb", "c1.aaa", "c2.rgb", "c2.aaa",
                                             "tex.rgb",  "tex.aaa",  "ras.rgb", "ras.aaa", "vec3(1.0)", "vec3(0.5)", "konst.rgb", "vec3(0.0)"};
static const char *const alpha_inputs[8] = {"prev.a", "c0.a", "c1.a", "c2.a", "tex.a", "ras.a", "konst.a", "0.0"};
static const char *const registers[4] = {"prev", "c0", "c1", "c2"};
static const char *const fractions[8] = {"1.0", "0.875", "0.75", "0.625", "0.5", "0.375", "0.25", "0.125"};

static void konst_expression(char *out, size_t size, unsigned selection, bool alpha) {
    static const char channel[4] = {'r', 'g', 'b', 'a'};
    if (selection < 8)
        snprintf(out, size, alpha ? "%s" : "vec3(%s)", fractions[selection]);
    else if (selection < 12)
        snprintf(out, size, alpha ? "0.0" : "vec3(0.0)");
    else if (selection < 16)
        snprintf(out, size, alpha ? "0.0" : "u_konst[%u].rgb", selection - 12);
    else if (alpha)
        snprintf(out, size, "u_konst[%u].%c", selection & 3, channel[(selection - 16) / 4]);
    else
        snprintf(out, size, "u_konst[%u].%c%c%c", selection & 3, channel[(selection - 16) / 4], channel[(selection - 16) / 4],
                 channel[(selection - 16) / 4]);
}

static void swizzle(char out[5], uint8_t table) {
    static const char channel[4] = {'r', 'g', 'b', 'a'};
    for (int i = 0; i < 4; i++)
        out[i] = channel[(table >> (2 * i)) & 3];
    out[4] = 0;
}

static const char *comparison(unsigned function, const char *value, const char *reference, char *out, size_t size) {
    static const char *const ops[8] = {NULL, "<", "==", "<=", ">", "!=", ">=", NULL};
    if (function == 0)
        return "false";
    if (function == 7)
        return "true";
    snprintf(out, size, "(%s %s %s)", value, ops[function], reference);
    return out;
}

// One combiner stage's formula, (d +/- mix(a, b, c) + bias) * scale, written without the
// parts that a constant 0 or 1 input makes trivial (most stages have some): the same
// value, fewer operations per pixel. `zero` and `one` are the texts of those constants.
static void stage_expression(char *out, size_t size, const char *a, const char *b, const char *c, const char *d, bool subtract,
                             const char *bias, const char *scale, const char *zero, const char *one) {
    char term[160] = "", sum[224];
    bool a0 = !strcmp(a, zero), b0 = !strcmp(b, zero), c0 = !strcmp(c, zero), c1 = one && !strcmp(c, one), d0 = !strcmp(d, zero);
    if (c0)
        snprintf(term, sizeof term, "%s", a0 ? "" : a);
    else if (c1)
        snprintf(term, sizeof term, "%s", b0 ? "" : b);
    else if (a0 && b0)
        term[0] = 0;
    else if (a0)
        snprintf(term, sizeof term, "%s * %s", b, c);
    else if (b0)
        snprintf(term, sizeof term, "%s * (1.0 - %s)", a, c);
    else
        snprintf(term, sizeof term, "mix(%s, %s, %s)", a, b, c);
    if (!term[0])
        snprintf(sum, sizeof sum, "%s%s", d, bias);
    else if (d0)
        snprintf(sum, sizeof sum, "%s(%s)%s", subtract ? "-" : "", term, bias);
    else
        snprintf(sum, sizeof sum, "%s %s (%s)%s", d, subtract ? "-" : "+", term, bias);
    if (!strcmp(scale, "1.0"))
        snprintf(out, size, "%s", sum);
    else
        snprintf(out, size, "(%s) * %s", sum, scale);
}

static char *fragment_source(const Key *key, unsigned coords) {
    Text t = {0};
    emit(&t, "#version 120\n");
    for (unsigned i = 0; i < 8; i++)
        emit(&t, "uniform sampler2D u_tex%u;\n", i);
    emit(&t, "uniform vec4 u_color[4];\nuniform vec4 u_konst[4];\nuniform vec2 u_alpha_ref;\n"
             "uniform vec4 u_fog;\nuniform vec3 u_fog_color;\n"
             "varying vec4 v_color0;\nvarying vec4 v_color1;\n");
    for (unsigned i = 0; i < coords; i++)
        emit(&t, "varying vec3 v_tex%u;\n", i);
    bool result_clamped[2] = {false, false};  // the result register's colour, alpha
    if (key->fog & 7)
        emit(&t, "varying vec2 v_fog;\n");
    emit(&t, "void main() {\n  vec4 prev = u_color[0], c0 = u_color[1], c1 = u_color[2], c2 = u_color[3];\n"
             "  vec4 tex, ras, konst;\n");
    for (unsigned n = 0; n < key->stages; n++) {
        uint32_t ce = key->color_env[n], ae = key->alpha_env[n];
        unsigned map = key->order[n] & 7, coord = (key->order[n] >> 3) & 7, enabled = (key->order[n] >> 6) & 1, channel = (key->order[n] >> 7) & 7;
        char swap[5], kc[64], ka[64];
        emit(&t, "  // stage %u\n", n);
        swizzle(swap, key->swap[(ae >> 2) & 3]);
        if (enabled && coord < coords)
            emit(&t, "  tex = texture2D(u_tex%u, v_tex%u.xy / v_tex%u.z).%s;\n", map, coord, coord, swap);
        else
            emit(&t, "  tex = vec4(1.0);\n");
        swizzle(swap, key->swap[ae & 3]);
        emit(&t, "  ras = %s.%s;\n", channel == 0 ? "v_color0" : channel == 1 ? "v_color1" : "vec4(0.0)", swap);
        konst_expression(kc, sizeof kc, key->konst[n] & 31, false);
        konst_expression(ka, sizeof ka, (key->konst[n] >> 5) & 31, true);
        emit(&t, "  konst = vec4(%s, %s);\n", kc, ka);

        static const char *const bias[3] = {"", " + 0.5", " - 0.5"};
        static const char *const scale[4] = {"1.0", "2.0", "4.0", "0.5"};
        unsigned ca = (ce >> 12) & 15, cb = (ce >> 8) & 15, cc = (ce >> 4) & 15, cd = ce & 15;
        unsigned cbias = (ce >> 16) & 3, csub = (ce >> 18) & 1, cclamp = (ce >> 19) & 1, cscale = (ce >> 20) & 3, cdest = (ce >> 22) & 3;
        emit(&t, "  {\n");
        char formula[320];
        if (cbias != 3) {
            stage_expression(formula, sizeof formula, color_inputs[ca], color_inputs[cb], color_inputs[cc], color_inputs[cd], csub,
                             bias[cbias], scale[cscale], color_inputs[15], color_inputs[12]);
            emit(&t, "    vec3 color = %s;\n", formula);
        } else  // compare mode: add c where a compares with b (per channel here; the wider modes are approximated)
            emit(&t, "    vec3 color = %s + %s * vec3(%s(%s, %s));\n", color_inputs[cd], color_inputs[cc],
                 csub ? "equal" : "greaterThan", color_inputs[ca], color_inputs[cb]);
        unsigned aa = (ae >> 13) & 7, ab = (ae >> 10) & 7, ac = (ae >> 7) & 7, ad = (ae >> 4) & 7;
        unsigned abias = (ae >> 16) & 3, asub = (ae >> 18) & 1, aclamp = (ae >> 19) & 1, ascale = (ae >> 20) & 3, adest = (ae >> 22) & 3;
        if (abias != 3) {
            stage_expression(formula, sizeof formula, alpha_inputs[aa], alpha_inputs[ab], alpha_inputs[ac], alpha_inputs[ad], asub,
                             bias[abias], scale[ascale], alpha_inputs[7], NULL);
            emit(&t, "    float alpha = %s;\n", formula);
        } else
            emit(&t, "    float alpha = %s + ((%s %s %s) ? %s : 0.0);\n", alpha_inputs[ad], alpha_inputs[aa], asub ? "==" : ">",
                 alpha_inputs[ab], alpha_inputs[ac]);
        emit(&t, "    %s.rgb = clamp(color, %s);\n", registers[cdest], cclamp ? "0.0, 1.0" : "-4.0, 4.0");
        emit(&t, "    %s.a = clamp(alpha, %s);\n  }\n", registers[adest], aclamp ? "0.0, 1.0" : "-4.0, 4.0");
        if (cdest == 0)
            result_clamped[0] = cclamp;
        if (adest == 0)
            result_clamped[1] = aclamp;
    }
    // The alpha test: two comparisons against references, joined by and / or / xor / xnor.
    unsigned f0 = key->alpha_test & 7, f1 = (key->alpha_test >> 3) & 7, logic = (key->alpha_test >> 6) & 3;
    static const char *const joins[4] = {"&&", "||", "!=", "=="};
    char b0[96], b1[96];
    if (!result_clamped[0] || !result_clamped[1])  // not already within 0..1 from its last stage
        emit(&t, "  prev = clamp(prev, 0.0, 1.0);\n");
    // Discarding pixels is slow on the Vita's graphics chip; leave the test out when its
    // outcome does not depend on the pixel. (and: both always; or: either always; xor of a
    // never and an always.)
    bool always = (logic == 0 && f0 == 7 && f1 == 7) || (logic == 1 && (f0 == 7 || f1 == 7)) ||
                  (logic == 2 && ((f0 == 7 && f1 == 0) || (f0 == 0 && f1 == 7))) ||
                  (logic == 3 && ((f0 == 7 && f1 == 7) || (f0 == 0 && f1 == 0)));
    if (!always) {
        emit(&t, "  float a8 = floor(prev.a * 255.0 + 0.5);\n");
        emit(&t, "  if (!(%s %s %s)) discard;\n", comparison(f0, "a8", "u_alpha_ref.x", b0, sizeof b0), joins[logic],
             comparison(f1, "a8", "u_alpha_ref.y", b1, sizeof b1));
    }
    // Fog: the hardware turns the pixel's 24-bit depth z into a distance, ze = A / (B -
    // (z >> shift)) for a perspective view and A * z for an orthographic one (as Dolphin
    // documents it), and past the start distance c the colour moves toward the fog colour
    // along the selected curve. z is far + range * (clip z / clip w), so ze is a ratio of
    // two expressions linear in clip z and w: the vertex shader computes both (v_fog) and
    // one division here gives ze. (z's rounding to a whole number is left out.)
    unsigned curve = key->fog & 7;
    if (curve) {
        emit(&t, "  float fog = clamp(v_fog.x / v_fog.y - u_fog.y, 0.0, 1.0);\n");
        if (curve == 4)
            emit(&t, "  fog = 1.0 - exp2(-8.0 * fog);\n");
        else if (curve == 5)
            emit(&t, "  fog = 1.0 - exp2(-8.0 * fog * fog);\n");
        else if (curve == 6)
            emit(&t, "  fog = exp2(-8.0 * (1.0 - fog));\n");
        else if (curve == 7)
            emit(&t, "  fog = 1.0 - fog; fog = exp2(-8.0 * fog * fog);\n");
        emit(&t, "  prev.rgb = mix(prev.rgb, u_fog_color, fog);\n");
    }
    emit(&t, "  gl_FragColor = prev;\n}\n");
    return t.text;
}

// The GameCube's transform stage: position and normal by the matrix the vertex names,
// the two colour channels (material, ambient, up to eight lights), and texture-coordinate
// generation, each through a matrix and optionally a second "post" matrix. Matrix memory
// is passed whole as uniform arrays; vertices carry their matrix rows (gx_vertex.c).
// Colours are worked in 0..255 as on the hardware, and handed on as 0..1.
static void emit_channel(Text *t, unsigned channel, bool alpha, uint32_t control) {
    const char *part = alpha ? "a" : "rgb", *type = alpha ? "float" : "vec3";
    bool material_from_vertex = control & 1, lit = control & 2, ambient_from_vertex = control & 0x40;
    unsigned diffuse = (control >> 7) & 3, attenuation = (control >> 9) & 3;
    unsigned mask = ((control >> 2) & 0xF) | (((control >> 11) & 0xF) << 4);
    emit(t, "  {\n    %s mat = %s.%s;\n", type,
         material_from_vertex ? (channel ? "vc1" : "vc0") : (channel ? "u_material[1]" : "u_material[0]"), part);
    if (!lit) {
        emit(t, "    out%u.%s = mat / 255.0;\n  }\n", channel, part);
        return;
    }
    emit(t, "    %s sum = %s.%s;\n", type, ambient_from_vertex ? (channel ? "vc1" : "vc0") : (channel ? "u_ambient[1]" : "u_ambient[0]"), part);
    for (unsigned i = 0; i < 8; i++)
        if (mask & (1u << i))
            emit(t, "    sum += light(%u, %u, %u, eye, n) * u_light_color[%u].%s;\n", i, attenuation, diffuse, i, part);
    emit(t, "    out%u.%s = mat * clamp(sum, 0.0, 255.0) / (255.0 * 255.0);\n  }\n", channel, part);
}

static char *vertex_source(const Key *key) {
    Text t = {0};
    if (key->flat) {  // placed by the CPU: position, colours and texture coordinates as given
        emit(&t, "#version 120\nattribute vec3 a_position;\nattribute vec4 a_color0;\nattribute vec4 a_color1;\n"
                 "varying vec4 v_color0;\nvarying vec4 v_color1;\n");
        for (unsigned i = 0; i < key->texgens; i++)
            emit(&t, "attribute vec2 a_tex%u;\nvarying vec3 v_tex%u;\n", i, i);
        emit(&t, "void main() {\n  gl_Position = vec4(a_position, 1.0);\n  v_color0 = a_color0;\n  v_color1 = a_color1;\n");
        for (unsigned i = 0; i < key->texgens; i++)
            emit(&t, "  v_tex%u = vec3(a_tex%u, 1.0);\n", i, i);
        emit(&t, "}\n");
        return t.text;
    }
    emit(&t, "#version 120\n"
             "attribute vec3 a_position;\nattribute vec3 a_normal;\nattribute vec4 a_color0;\nattribute vec4 a_color1;\n"
             "attribute vec4 a_matrix0;\nattribute vec4 a_matrix1;\n");
    unsigned sources = 0;  // which raw texture coordinates the texgens read
    for (unsigned i = 0; i < key->texgens; i++) {
        unsigned source = (key->texgen[i] >> 7) & 31;
        if (source >= 5 && source <= 12)
            sources |= 1u << (source - 5);
    }
    for (unsigned i = 0; i < 8; i++)
        if (sources & (1u << i))
            emit(&t, "attribute vec2 a_tex%u;\n", i);
    for (unsigned i = 0; i < key->texgens; i++)
        emit(&t, "varying vec3 v_tex%u;\n", i);
    emit(&t, "uniform vec4 u_projection[2];\nuniform vec4 u_matrix[64];\nuniform vec4 u_normal[96];\nuniform vec4 u_post[64];\n"
             "uniform vec4 u_light[32];\nuniform vec4 u_light_color[8];\nuniform vec4 u_material[2];\nuniform vec4 u_ambient[2];\n"
             "varying vec4 v_color0;\nvarying vec4 v_color1;\nuniform vec4 u_fogv;\nvarying vec2 v_fog;\n"
             // One light's contribution: attenuation times the diffuse term (the light's colour is applied by the caller).
             "float light(int i, int attenuation, int diffuse, vec3 eye, vec3 n) {\n"
             "  vec4 l1 = u_light[4 * i + 1], l2 = u_light[4 * i + 2], l3 = u_light[4 * i + 3];\n"
             "  vec3 cos_att = l1.xyz, dist_att = vec3(l1.w, l2.x, l2.y), position = vec3(l2.z, l2.w, l3.x), direction = l3.yzw;\n"
             "  vec3 to_light = position - eye;\n  float dist2 = dot(to_light, to_light), dist = sqrt(dist2);\n"
             "  if (dist > 0.0) to_light /= dist;\n  float att = 1.0;\n"
             "  if (attenuation == 1) {\n"
             "    float a = dot(n, to_light) >= 0.0 ? max(0.0, dot(n, direction)) : 0.0;\n"
             "    float d = dist_att.x + dist_att.y * a + dist_att.z * a * a;\n"
             "    att = d != 0.0 ? max(0.0, cos_att.x + cos_att.y * a + cos_att.z * a * a) / d : 0.0;\n"
             "  } else if (attenuation == 3) {\n"
             "    float a = max(0.0, dot(to_light, direction));\n"
             "    float d = dist_att.x + dist_att.y * dist + dist_att.z * dist2;\n"
             "    att = d != 0.0 ? max(0.0, cos_att.x + cos_att.y * a + cos_att.z * a * a) / d : 0.0;\n"
             "  }\n"
             "  float facing = dot(to_light, n);\n"
             "  return att * (diffuse == 0 ? 1.0 : diffuse == 1 ? facing : max(0.0, facing));\n}\n"
             "void main() {\n"
             // Matrix indices arrive as bytes scaled to 0..1. They are made whole numbers
             // with floor() before int(): the Vita rounds a float used as an array index
             // to the nearest whole number, so int(33.5) would read row 34.
             "  vec4 mi0 = floor(a_matrix0 * 255.0 + 0.5), mi1 = floor(a_matrix1 * 255.0 + 0.5);\n"
             "  int pm = int(mi0.x);\n  vec4 p4 = vec4(a_position, 1.0);\n"
             "  vec3 eye = vec3(dot(u_matrix[pm], p4), dot(u_matrix[pm + 1], p4), dot(u_matrix[pm + 2], p4));\n"
             "  int nm = int(mod(mi0.x, 32.0));\n"
             "  vec3 n = vec3(dot(u_normal[nm].xyz, a_normal), dot(u_normal[nm + 1].xyz, a_normal), dot(u_normal[nm + 2].xyz, a_normal));\n"
             "  if (dot(n, n) > 0.0) n = normalize(n);\n"
             "  vec4 vc0 = a_color0 * 255.0, vc1 = a_color1 * 255.0;\n"
             "  vec4 out0 = a_color0, out1 = a_color1;\n");
    for (unsigned c = 0; c < key->channels && c < 2; c++) {
        emit_channel(&t, c, false, key->channel_control[c]);
        emit_channel(&t, c, true, key->channel_control[2 + c]);
    }
    emit(&t, "  v_color0 = out0;\n  v_color1 = out1;\n");
    static const char *const matrix_of[8] = {"mi0.y", "mi0.z", "mi0.w", "mi1.x", "mi1.y", "mi1.z", "mi1.w", "mi1.w"};
    for (unsigned i = 0; i < key->texgens; i++) {
        uint32_t info = key->texgen[i];
        unsigned projection = (info >> 1) & 1, input_form = (info >> 2) & 1, type = (info >> 4) & 7, source = (info >> 7) & 31;
        emit(&t, "  {\n    vec4 src = vec4(0.0, 0.0, 1.0, 1.0);\n");
        if (source == 0)
            emit(&t, "    src.xyz = a_position;\n");
        else if (source == 1)
            emit(&t, "    src.xyz = a_normal;\n");
        else if (source >= 5 && source <= 12)
            emit(&t, "    src.xy = a_tex%u;\n", source - 5);
        if (!input_form)
            emit(&t, "    src.z = 1.0;\n");
        if (type == 2 || type == 3) {
            emit(&t, "    vec3 st = vec3(out%u.rg, 1.0);\n", type - 2);
        } else {
            emit(&t, "    int tm = int(%s);\n", matrix_of[i]);
            emit(&t, "    vec3 st = vec3(dot(u_matrix[tm], src), dot(u_matrix[tm + 1], src), %s);\n",
                 projection ? "dot(u_matrix[tm + 2], src)" : "1.0");
        }
        if (key->dual) {
            uint32_t post = key->post[i];
            emit(&t, "    vec3 v = st;\n");
            if (post & 0x100)
                emit(&t, "    v = normalize(v);\n");
            emit(&t, "    vec4 v4 = vec4(v, 1.0);\n    st = vec3(dot(u_post[%u], v4), dot(u_post[%u], v4), dot(u_post[%u], v4));\n",
                 post & 63, (post & 63) + 1, (post & 63) + 2);
        }
        emit(&t, "    v_tex%u = st;\n  }\n", i);
    }
    // Projection: six parameters and the kind (0 perspective, 1 orthographic), as the game loads them.
    emit(&t, "  vec4 clip;\n"
             "  vec4 pa = u_projection[0], pb = u_projection[1];\n"
             "  if (pb.z < 0.5)\n"
             "    clip = vec4(pa.x * eye.x + pa.y * eye.z, pa.z * eye.y + pa.w * eye.z, pb.x * eye.z + pb.y, -eye.z);\n"
             "  else\n"
             "    clip = vec4(pa.x * eye.x + pa.y, pa.z * eye.y + pa.w, pb.x * eye.z + pb.y, 1.0);\n"
             // The GameCube's depth runs from -w (near) to 0 (far); OpenGL's from -w to +w.
             "  gl_Position = vec4(clip.xy, 2.0 * clip.z + clip.w, clip.w);\n");
    if (key->fog & 7)  // the two expressions whose ratio is the pixel's fog distance
        emit(&t, "  v_fog = vec2(u_fogv.x * clip.w + u_fogv.y * clip.z, u_fogv.z * clip.w + u_fogv.w * clip.z);\n");
    emit(&t, "}\n");
    return t.text;
}

#if defined(__vita__)
// The Vita compiles shaders on the console, about 0.7 s each. Each linked program is kept
// on the memory card, under a hash of its two shaders' text, and loaded from there next
// time. Whole programs, not single shaders: vitaGL translates a vertex and a fragment
// shader together and matches the values passed between them, so a shader from one pair
// does not always fit another.
#include <sys/stat.h>
#define PROGRAM_FOLDER "ux0:data/rayman3/programs"

static void kept_name(char *name, size_t room, const char *vs, const char *fs) {
    uint64_t h = 0xcbf29ce484222325ull;  // FNV-1a over both texts, with a separator
    for (const char *s = vs; *s; s++)
        h = (h ^ (uint8_t)*s) * 0x100000001b3ull;
    h = (h ^ 0xff) * 0x100000001b3ull;
    for (const char *s = fs; *s; s++)
        h = (h ^ (uint8_t)*s) * 0x100000001b3ull;
    snprintf(name, room, PROGRAM_FOLDER "/%016llx-%u-%u.bin", (unsigned long long)h, (unsigned)strlen(vs),
             (unsigned)strlen(fs));
}

static bool load_kept(GLuint program, const char *vs, const char *fs) {
    char name[128];
    kept_name(name, sizeof name, vs, fs);
    FILE *f = fopen(name, "rb");
    if (!f)
        return false;
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    void *binary = size > 0 ? malloc(size) : NULL;
    bool ok = binary && fread(binary, 1, size, f) == (size_t)size;
    fclose(f);
    if (ok)
        glProgramBinary(program, 0, binary, (GLsizei)size);
    free(binary);
    return ok;
}

static void keep(GLuint program, const char *vs, const char *fs) {
    GLint size = 0;
    glGetProgramiv(program, GL_PROGRAM_BINARY_LENGTH, &size);
    void *binary = size > 0 ? malloc(size) : NULL;
    if (!binary)
        return;
    GLsizei length = 0;
    GLenum format = 0;
    glGetProgramBinary(program, size, &length, &format, binary);
    mkdir("ux0:data/rayman3", 0777);
    mkdir(PROGRAM_FOLDER, 0777);
    char name[128], partial[136];
    kept_name(name, sizeof name, vs, fs);
    snprintf(partial, sizeof partial, "%s.part", name);
    FILE *f = length > 0 && length <= size ? fopen(partial, "wb") : NULL;
    if (f) {
        bool ok = fwrite(binary, 1, length, f) == (size_t)length;
        ok = fclose(f) == 0 && ok;
        if (ok)
            rename(partial, name);  // a file cut short by a crash is never loaded
        else
            remove(partial);
    }
    free(binary);
}
#endif

unsigned gx_shaders_compiled, gx_shaders_loaded;

static GLuint compile(GLenum type, const char *source) {
    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, NULL);
    glCompileShader(shader);
    GLint ok = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetShaderInfoLog(shader, sizeof log, NULL, log);
        r3_log("gfx: shader did not compile: %s\n%s", log, source);
    }
    return shader;
}

// Builds the program from the two texts, or loads it as kept (Vita).
static GLuint build_program(const char *vs, const char *fs) {
    GLuint program = glCreateProgram();
#if defined(__vita__)
    if (load_kept(program, vs, fs)) {
        gx_shaders_loaded++;
        return program;
    }
#endif
    glAttachShader(program, compile(GL_VERTEX_SHADER, vs));
    glAttachShader(program, compile(GL_FRAGMENT_SHADER, fs));
    glBindAttribLocation(program, GX_ATTR_POSITION, "a_position");
    glBindAttribLocation(program, GX_ATTR_NORMAL, "a_normal");
    glBindAttribLocation(program, GX_ATTR_COLOR0, "a_color0");
    glBindAttribLocation(program, GX_ATTR_COLOR1, "a_color1");
    glBindAttribLocation(program, GX_ATTR_MATRIX0, "a_matrix0");
    glBindAttribLocation(program, GX_ATTR_MATRIX1, "a_matrix1");
    for (unsigned i = 0; i < 8; i++) {
        char name[16];
        snprintf(name, sizeof name, "a_tex%u", i);
        glBindAttribLocation(program, GX_ATTR_TEX0 + i, name);
    }
    glLinkProgram(program);  // vitaGL compiles here: it binds attributes at link time
    gx_shaders_compiled++;
    GLint ok = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &ok);
    if (!ok)
        r3_log("gfx: shader program did not link");
#if defined(__vita__)
    else
        keep(program, vs, fs);
#endif
    return program;
}

static Array find_array(GLuint program, const char *name) {
    Array a = {glGetUniformLocation(program, name), 0};
    if (a.location == -1)
        return a;
    a.size = 1;
    GLint count = 0;
    glGetProgramiv(program, GL_ACTIVE_UNIFORMS, &count);
    size_t length = strlen(name);
    for (GLint i = 0; i < count; i++) {
        char found[64] = "";
        GLsizei written = 0;
        GLint size = 0;
        GLenum type = 0;
        glGetActiveUniform(program, (GLuint)i, sizeof found, &written, &size, &type, found);
        // Listed as "name" or as "name[0]".
        if (!strncmp(found, name, length) && (found[length] == 0 || !strcmp(found + length, "[0]"))) {
            a.size = size;
            break;
        }
    }
    return a;
}

static void set_array(Array a, int count, const float *values) {
    if (a.location != -1 && a.size > 0)
        glUniform4fv(a.location, count < a.size ? count : a.size, values);
}

static GLuint current_program;
static unsigned current_version = ~0u;
static bool current_flat;

void gx_shader_forget(void) { current_version = ~0u, current_program = 0; }

bool gx_shader_use(void) {
    if (current_version == gx_state_version && current_program && current_flat == gx_flat_draw)
        return true;  // no register has changed since the last draw: same program, same uniforms, same textures
    static Key key;  // static: zeroed padding, so hashing and comparing whole keys is sound
    current_key(&key);
    uint32_t h = key_hash(&key);
    static unsigned last;
    Program *p = NULL;
    if (last < program_count && programs[last].key_hash == h && !memcmp(&programs[last].key, &key, sizeof key))
        p = &programs[last];
    for (unsigned i = 0; i < program_count && !p; i++)
        if (programs[i].key_hash == h && !memcmp(&programs[i].key, &key, sizeof key))
            p = &programs[i], last = i;
    if (!p) {
        unsigned coords = key.texgens;
        if (program_count == program_room) {
            program_room = program_room ? program_room * 2 : 64;
            programs = realloc(programs, program_room * sizeof *programs);
        }
        last = program_count;
        p = &programs[program_count++];
        memset(p, 0, sizeof *p);
        p->key = key;
        p->key_hash = h;
        for (int i = 0; i < 72; i++)
            p->last_small[i] = -1e30f;
        char *vs = vertex_source(&key), *fs = fragment_source(&key, coords);
        r3_log("gfx: material %u: %u stages, %u texture coordinates, shaders of %u + %u characters", program_count,
               (unsigned)key.stages, coords, (unsigned)strlen(vs), (unsigned)strlen(fs));
        GLuint program = build_program(vs, fs);
        free(vs);
        free(fs);
        p->program = program;
        p->projection = find_array(program, "u_projection");
        p->colors = find_array(program, "u_color");
        p->konsts = find_array(program, "u_konst");
        p->alpha_ref = glGetUniformLocation(program, "u_alpha_ref");
        p->fog = glGetUniformLocation(program, "u_fog");
        p->matrices = find_array(program, "u_matrix");
        p->normals = find_array(program, "u_normal");
        p->posts = find_array(program, "u_post");
        p->lights = find_array(program, "u_light");
        p->light_colors = find_array(program, "u_light_color");
        p->material = find_array(program, "u_material");
        p->ambient = find_array(program, "u_ambient");
        for (int i = 0; i < XF_BLOCKS; i++)
            p->seen[i] = gx_xf_generation[i] - 1;
        for (int i = 0; i < 64 + 96 + 64; i++)
            p->seen_row[i] = gx_row_generation[i] - 1;
        p->fog_color = glGetUniformLocation(program, "u_fog_color");
        p->depth = glGetUniformLocation(program, "u_fogv");
        for (unsigned i = 0; i < 8; i++) {
            char name[16];
            snprintf(name, sizeof name, "u_tex%u", i);
            p->samplers[i] = glGetUniformLocation(program, name);
        }
    }
    if (current_program != p->program)
        glUseProgram(p->program);
    current_program = p->program;
    current_version = gx_state_version;
    current_flat = gx_flat_draw;
    // Transform memory, the parts that changed since this program last had them. The
    // words are floats as loaded. Each array is set from its first row up to the last row
    // loaded since: vitaGL finds an array only by its own name, never an element of it
    // ("u_matrix[5]"), so a part cannot start in the middle. All arrays are of vec4: an
    // array of float reached the Vita's shaders with its elements in the wrong places
    // (vitaGL and the shader compiler space them differently), and vec3 has the same risk.
    const struct {
        int block, first, rows, width;
        unsigned base;
        Array array;
    } memories[3] = {{XF_POSITION, 0, 64, 4, 0x000, p->matrices},
                     {XF_NORMAL, 64, 96, 3, 0x400, p->normals},
                     {XF_POST, 160, 64, 4, 0x500, p->posts}};
    for (int m = 0; m < 3; m++) {
        if (p->seen[memories[m].block] == gx_xf_generation[memories[m].block])
            continue;
        p->seen[memories[m].block] = gx_xf_generation[memories[m].block];
        int rows = 0;  // rows to set: up to and including the last that changed
        for (int r = 0; r < memories[m].rows; r++) {
            int i = memories[m].first + r;
            if (p->seen_row[i] != gx_row_generation[i])
                p->seen_row[i] = gx_row_generation[i], rows = r + 1;
        }
        if (rows == 0)
            continue;
        const float *data = (const float *)&gx.xf[memories[m].base];
        if (memories[m].width == 3) {  // normal rows are three words: set as vec4 rows
            static float rows4[96 * 4];
            for (int r = 0; r < rows; r++)
                memcpy(rows4 + 4 * r, data + 3 * r, 3 * sizeof(float)), rows4[4 * r + 3] = 0;
            data = rows4;
        }
        set_array(memories[m].array, rows, data);
    }
    if (p->seen[XF_LIGHTS] != gx_xf_generation[XF_LIGHTS]) {
        float colors8[32];
        for (int i = 0; i < 8; i++)
            for (int k = 0; k < 4; k++)
                colors8[4 * i + k] = (float)((gx.xf[0x600 + 16 * i + 3] >> (24 - 8 * k)) & 0xFF);
        set_array(p->lights, 32, (const float *)&gx.xf[0x600]);
        set_array(p->light_colors, 8, colors8);
        p->seen[XF_LIGHTS] = gx_xf_generation[XF_LIGHTS];
    }
    // The small uniforms, packed in one array so unchanged values are skipped at once.
    float small[72];
    for (int c = 0; c < 2; c++)
        for (int k = 0; k < 4; k++)
            small[4 * c + k] = (float)((gx.xf_reg[0x0C + c] >> (24 - 8 * k)) & 0xFF),      // material: 0..7
            small[8 + 4 * c + k] = (float)((gx.xf_reg[0x0A + c] >> (24 - 8 * k)) & 0xFF);  // ambient: 8..15
    for (int i = 0; i < 6; i++)
        small[16 + i] = gx_float(gx.xf_reg[0x20 + i]);  // projection: 16..22
    small[22] = (float)(gx.xf_reg[0x26] & 1), small[23] = 0;
    for (int i = 0; i < 4; i++)
        for (int k = 0; k < 4; k++)
            small[24 + 4 * i + k] = gx.tev_color[i][k] / 255.0f, small[40 + 4 * i + k] = gx.tev_konst[i][k] / 255.0f;
    small[56] = (float)(gx.bp[0xF3] & 0xFF), small[57] = (float)((gx.bp[0xF3] >> 8) & 0xFF);
    float fog[11] = {0};  // A, c, B, 2^shift, colour; then the four factors of v_fog
    if (key.fog & 7) {
        // A and c are stored as sign, 8-bit exponent, 11-bit mantissa: the top of a float.
        uint32_t a = gx.bp[0xEE], c = gx.bp[0xF1], color = gx.bp[0xF2];
        fog[0] = gx_float(((a >> 19) & 1) << 31 | ((a >> 11) & 0xFF) << 23 | (a & 0x7FF) << 12);
        fog[1] = gx_float(((c >> 19) & 1) << 31 | ((c >> 11) & 0xFF) << 23 | (c & 0x7FF) << 12);
        fog[2] = (float)(gx.bp[0xEF] & 0xFFFFFF), fog[3] = (float)(1u << (gx.bp[0xF0] & 31));
        fog[4] = ((color >> 16) & 0xFF) / 255.0f, fog[5] = ((color >> 8) & 0xFF) / 255.0f, fog[6] = (color & 0xFF) / 255.0f;
        // z = far + range * zn, with zn = clip z / clip w. Perspective: ze = A * 2^24 / (B - z / S)
        // = A * 2^24 * S * w / ((B * S - far) * w - range * clip z). Orthographic: ze = A * z / 2^24.
        double range = gx_float(gx.xf_reg[0x1C]), far_z = gx_float(gx.xf_reg[0x1F]), S = fog[3];
        if (key.fog & 8)
            fog[7] = (float)(fog[0] * far_z / 16777216.0), fog[8] = (float)(fog[0] * range / 16777216.0), fog[9] = 1, fog[10] = 0;
        else
            fog[7] = (float)(fog[0] * 16777216.0 * S), fog[8] = 0, fog[9] = (float)(fog[2] * S - far_z), fog[10] = (float)-range;
    }
    memcpy(small + 58, fog, sizeof fog);
    memset(small + 69, 0, 3 * sizeof(float));
    float *old = p->last_small;
    if (memcmp(old, small, 16 * sizeof(float))) {
        set_array(p->material, 2, small);
        set_array(p->ambient, 2, small + 8);
    }
    if (memcmp(old + 16, small + 16, 8 * sizeof(float)))
        set_array(p->projection, 2, small + 16);
    if (memcmp(old + 24, small + 24, 16 * sizeof(float)))
        set_array(p->colors, 4, small + 24);
    if (memcmp(old + 40, small + 40, 16 * sizeof(float)))
        set_array(p->konsts, 4, small + 40);
    if (memcmp(old + 56, small + 56, 2 * sizeof(float)))
        glUniform2f(p->alpha_ref, small[56], small[57]);
    if ((key.fog & 7) && memcmp(old + 58, small + 58, 11 * sizeof(float))) {
        glUniform4f(p->fog, fog[0], fog[1], fog[2], fog[3]);
        glUniform3f(p->fog_color, fog[4], fog[5], fog[6]);
        glUniform4f(p->depth, fog[7], fog[8], fog[9], fog[10]);
    }
    if (old[0] < -1e29f)  // first use: the samplers
        for (unsigned i = 0; i < 8; i++)
            if (p->samplers[i] != -1)
                glUniform1i(p->samplers[i], (GLint)i);
    memcpy(old, small, sizeof small);
    // Bind the textures the stages use.
    uint64_t t0 = gx_now_ns();
    for (unsigned n = 0; n < key.stages; n++)
        if ((key.order[n] >> 6) & 1)
            gx_texture_bind(key.order[n] & 7);
    gx_profile.texture_ns += gx_now_ns() - t0;
    return true;
}
