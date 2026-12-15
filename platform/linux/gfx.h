/*
 * ReplicantX0X - Linux/SDL2 front-end
 * gfx.h : tiny immediate-mode drawing layer (rects + bitmap font) on top of
 * SDL_Renderer. Logical resolution 640x480, scaled to any panel
 * (RG353 640x480, RG34XX 720x480, RGB30 720x720, desktop window...).
 *
 * Copyright (c) 2026 Daniel Rojas Grasset (DanimanX) - MIT License
 */
#ifndef RX_GFX_H
#define RX_GFX_H

#include <SDL.h>
#include <stdint.h>

#define GFX_W 640
#define GFX_H 480

typedef uint32_t gfx_color; /* 0xRRGGBB */

enum { FONT_BIG = 0, FONT_SMALL = 1 };

int  gfx_init(int fullscreen, int scale);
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
