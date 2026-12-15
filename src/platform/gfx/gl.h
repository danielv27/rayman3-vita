// OpenGL, limited to what OpenGL ES 2 and vitaGL also have (CLAUDE.md rule 9).
#ifndef R3_GL_H
#define R3_GL_H

#if defined(__vita__)
#include <vitaGL.h>
// vitaGL has no bitwise logic operation between new and stored pixels.
#define R3_GL_NO_LOGIC_OP 1
#elif defined(__APPLE__)
#define GL_SILENCE_DEPRECATION 1
#include <OpenGL/gl.h>
#include <OpenGL/glext.h>
#endif

#endif
