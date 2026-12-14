/* gfx.h - platform layer: CGA 640x200 (Turbo C / DOS) or headless host (testing) */
#ifndef GFX_H
#define GFX_H
#define SCR_W 640
#define SCR_H 200
#define TH    12            /* tile height in scanlines (original: 16) */

void gfx_init(void);
void gfx_shutdown(void);
void gfx_cls(void);
/* blit a w-byte x h-row 1bpp bitmap (MSB = leftmost) at byte column xb, scanline y */
void gfx_put(int xb, int y, const unsigned char *d, int wb, int h, int overlay);
void gfx_invert(void);                 /* invert whole screen (title blink) */
int  key_poll(void);                   /* -1 if no key pending; consumes the key */
int  key_wait(long ms);                /* wait for key (blocking, timeout -> -1) */
void tick_ms(int ms);
#endif
