/* host_main.c - headless harness: runs the port with a key script and prints per-frame state */
#include <stdio.h>
#include <stdlib.h>
#include "../src/land.c"
extern void host_set_script(const int *k, int n);
extern void host_dump_pbm(const char *fn);
int main(int argc, char **argv)
{
    static int keys[200000]; int n = 0, v;
    FILE *f = fopen(argv[1], "r");
    while (fscanf(f, "%d", &v) == 1) keys[n++] = v;
    fclose(f);
    gfx_init(); game_init(); new_game();
    host_set_script(keys, n);
    play();
    if (argc > 2) host_dump_pbm(argv[2]);
    return 0;
}
