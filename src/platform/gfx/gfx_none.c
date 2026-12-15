// Built when SDL3 is not available: the game runs without a picture.
#include "gfx.h"

bool r3_gfx_init(const R3GfxOptions *options) {
    (void)options;
    return false;
}
bool r3_gfx_active(void) { return false; }
void r3_gfx_write(const uint8_t *bytes, unsigned count) { (void)bytes, (void)count; }
void r3_gfx_retrace(void) {}
unsigned r3_gfx_frames_presented(void) { return 0; }
void r3_gfx_restart(void) {}
void r3_gfx_shoot_next(const char *path) { (void)path; }
void r3_gfx_shoot(const char *path) { (void)path; }
void r3_gfx_set_draw_limit(unsigned draws) { (void)draws; }
void r3_gfx_record_frame(unsigned frame, const char *path) { (void)frame, (void)path; }
unsigned r3_gfx_state_size(void) { return 0; }
void gx_profile_add_finish(uint64_t ns) { (void)ns; }
void gx_profile_add_cpu(uint64_t ns) { (void)ns; }
void r3_gfx_profile(char *out, unsigned size, unsigned frames) {
    (void)frames;
    if (size)
        out[0] = 0;
}
void r3_gfx_set_state(const void *state) { (void)state; }
bool r3_gfx_snapshot(const char *path) {
    (void)path;
    return false;
}
