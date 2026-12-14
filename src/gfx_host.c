/* gfx_host.c - headless backend used for testing on a PC (gcc). Not part of the DOS build. */
#include <stdio.h>
#include <string.h>
#include "gfx.h"
unsigned char host_fb[SCR_H][80];
static const int *script; static int nscript, spos;
int host_script_done = 0;
void host_set_script(const int *k, int n) { script = k; nscript = n; spos = 0; host_script_done = 0; }
void gfx_init(void) { memset(host_fb, 0, sizeof host_fb); }
void gfx_shutdown(void) {}
void gfx_cls(void) { memset(host_fb, 0, sizeof host_fb); }
void gfx_invert(void) { int y, x; for (y = 0; y < SCR_H; y++) for (x = 0; x < 80; x++) host_fb[y][x] ^= 0xFF; }
void gfx_put(int xb, int y, const unsigned char *d, int wb, int h, int overlay)
{
    int r, c;
    for (r = 0; r < h; r++) {
        if (y + r < 0 || y + r >= SCR_H) continue;
        for (c = 0; c < wb; c++) {
            if (xb + c < 0 || xb + c >= 80) continue;
            if (overlay) host_fb[y + r][xb + c] |= d[r * wb + c];
            else         host_fb[y + r][xb + c]  = d[r * wb + c];
        }
    }
}
int key_poll(void)
{
    if (spos >= nscript) { host_script_done = 1; return -1; }
    return script[spos++];
}
int key_wait(long ms) { (void)ms; return key_poll(); }
void tick_ms(int ms) { (void)ms; }
void host_dump_pbm(const char *fn)
{
    FILE *f = fopen(fn, "wb"); int y, x;
    fprintf(f, "P4\n640 200\n");
    for (y = 0; y < SCR_H; y++) for (x = 0; x < 80; x++) fputc(host_fb[y][x], f);
    fclose(f);
}
