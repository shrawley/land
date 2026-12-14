/* gfx_cga.c - IBM CGA 640x200 2-colour mode (mode 6), Turbo C 3.0 */
#include <dos.h>
#include <conio.h>
#include "gfx.h"

static unsigned char far *vram;

void gfx_init(void)
{
    union REGS r;
    r.x.ax = 0x0006;  int86(0x10, &r, &r);        /* 640x200x2 */
    vram = (unsigned char far *)MK_FP(0xB800, 0);
    gfx_cls();
}
void gfx_shutdown(void)
{
    union REGS r;
    r.x.ax = 0x0003;  int86(0x10, &r, &r);        /* back to 80x25 text */
}
void gfx_cls(void)
{
    unsigned i;
    for (i = 0; i < 0x4000; i++) vram[i] = 0;
}
void gfx_invert(void)
{
    unsigned i;
    for (i = 0; i < 0x2000; i++) { vram[i] ^= 0xFF; vram[0x2000 + i] ^= 0xFF; }
}
void gfx_put(int xb, int y, const unsigned char *d, int wb, int h, int overlay)
{
    int r, c, yy;
    unsigned char far *p;
    for (r = 0; r < h; r++) {
        yy = y + r;
        if (yy < 0 || yy >= SCR_H) continue;
        p = vram + ((yy & 1) ? 0x2000u : 0u) + (unsigned)(yy >> 1) * 80u + xb;
        if (overlay) for (c = 0; c < wb; c++) p[c] |= d[r * wb + c];
        else         for (c = 0; c < wb; c++) p[c]  = d[r * wb + c];
    }
}
/* keyboard: returns original-game key codes (see land.c header comment) */
static int translate(int c, int ext)
{
    if (ext) switch (c) {
        case 72: return '8';   /* up    */
        case 80: return '5';   /* down  */
        case 75: return '4';   /* left  */
        case 77: return '6';   /* right */
        case 71: return '7';   /* Home  = dig left  */
        case 73: return '9';   /* PgUp  = dig right */
        default: return -1;
    }
    switch (c) {
        case '8': case '5': case '4': case '6': case '7': case '9':
        case '0': case '1': case '2': case '3':
        case ' ': case 13: case 27: case ';': case 12: case 3: return c;
        case 'z': case 'Z': return '7';
        case 'x': case 'X': return '9';
        case 'q': case 'Q': return 'Q';
        default: return -1;
    }
}
int key_poll(void)
{
    int c, ext = 0;
    if (!kbhit()) return -1;
    c = getch();
    if (c == 0) { c = getch(); ext = 1; }
    return translate(c, ext);
}
int key_wait(long ms)
{
    long t = 0; int k;
    for (;;) {
        k = key_poll();
        if (k >= 0) return k;
        if (ms >= 0 && t >= ms) return -1;
        delay(10); t += 10;
    }
}
void tick_ms(int ms) { if (ms > 0) delay(ms); }
