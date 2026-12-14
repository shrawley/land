/* shot.c - render title and gameplay screens headless to PBM files */
#include <stdio.h>
#include "../src/land.c"
extern void host_set_script(const int *k, int n);
extern void host_dump_pbm(const char *fn);
int main(void)
{
    static int keys[400]; int i;
    gfx_init(); game_init();
    gfx_cls(); draw_logo(); gfx_put(19,10,t_press,4,TH,0); gfx_put(24,10,t_key,4,TH,0);
    host_dump_pbm("/tmp/shot_title.pbm");
    new_game(); levidx = 3;
    for (i = 0; i < 400; i++) keys[i] = (i < 60) ? '6' : (i < 90 ? '9' : '8');
    host_set_script(keys, 400);
    play();
    host_dump_pbm("/tmp/shot_game.pbm");
    return 0;
}
