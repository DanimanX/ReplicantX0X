/*
 * ReplicantX0X - Linux/SDL2 front-end
 * gfx.h : tiny immediate-mode drawing layer (rects + bitmap font) on top of
 * SDL_Renderer. The logical height is always 480; the logical width adapts
 * to the panel aspect ratio (640 on 4:3, 720 on 3:2, 854 on 16:9 such as the
 * TrimUI Smart Pro), clamped to GFX_W_MIN..GFX_W_MAX. Square panels (RGB30
 * 720x720) keep 640x480 with bars. The UI lays itself out with GFX_W.
 *
 * Copyright (c) 2026 Daniel Rojas Grasset (DanimanX) - MIT License
 */
#ifndef RX_GFX_H
#define RX_GFX_H

#include <SDL.h>
#include <stdint.h>

#define GFX_W_MIN 640
#define GFX_W_MAX 864
#define GFX_H 480

extern int gfx_w;          /* current logical width, set by gfx_init */
#define GFX_W gfx_w

typedef uint32_t gfx_color; /* 0xRRGGBB */

enum { FONT_BIG = 0, FONT_SMALL = 1 };

/* width: logical width to force (0 = auto: panel aspect when fullscreen,
 * 640 in a window). */
int  gfx_init(int fullscreen, int scale, int width);
void gfx_shutdown(void);
void gfx_begin(gfx_color clear);
void gfx_end(void);

void gfx_fill(int x, int y, int w, int h, gfx_color c);
void gfx_fill_a(int x, int y, int w, int h, gfx_color c, uint8_t alpha);
void gfx_rect(int x, int y, int w, int h, gfx_color c);
void gfx_hline(int x, int y, int w, gfx_color c);
void gfx_vline(int x, int y, int h, gfx_color c);

/* returns width in pixels */
int  gfx_text(int x, int y, int font, gfx_color c, const char* s);
int  gfx_textf(int x, int y, int font, gfx_color c, const char* fmt, ...);
int  gfx_text_w(int font, const char* s);
void gfx_text_center(int cx, int y, int font, gfx_color c, const char* s);

/* Save the current frame as BMP (used to produce README screenshots). */
int  gfx_screenshot(const char* path);

SDL_Window* gfx_window(void);

#endif
