/*
 * LAND  -  MS-DOS / CGA 640x200 port of the PDP-11 (RT-11) game LAND.SAV
 *
 * Turbo C 3.0, small model.  Logic is a function-by-function translation of the original
 * machine code (addresses in comments are the original octal addresses, e.g. [4714]).
 *
 * Original screen: 640x288, 8x16 tiles, 50x16 playfield.  Here: tiles are 8x12 (sprite rows
 * are OR-merged 16->12, see scl()), playfield 400x192, status panel on the right.
 *
 * Keys:  arrows / 8 5 4 6 = move   Z or 7 or Home = dig left   X or 9 or PgUp = dig right
 *        ESC = stand still   Q = back to title   Ctrl-L = faster   ; = skip level   Ctrl-C = quit
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <setjmp.h>
#include "gfx.h"
#include "assets.h"

#define MW 50
#define MH 16
#define MN (MW*MH)
#define LAVA 123                     /* '{' ; '{' '|' '}' '~' are the 4 animated lava frames */
#define KEY_IDLE 0xA0                /* [12674] "no key" */
#define KEY_STOP 0xE0

/* ------------------------------------------------------------------ state (original var addresses) */
static unsigned char map[MN + 64];   /* working copy of the level [34050] (+pad: lookups run past the end) */
static int  levidx;                  /* [12600] level pointer, as index in play order */
static int  anim;                    /* [12554] walk animation phase 0..4 */
static int  px, prow, pidx;          /* [12556] column, [12560] row (pixel y = 32+16*row), [12562] map index */
static unsigned delaycnt;            /* [12564] */
static int  lastkey;                 /* [12674] */
static unsigned movecnt = 480;             /* [12676] */
static int  jumpflag;                /* [12612] */
static int  idle_state, idle_timer;  /* [12614] [12616] */
static int  gold;                    /* [12620] gold pieces left */
static int  lives;                   /* [42246] "Attempts" */
static unsigned score;               /* [42250] */
static int  range_;                  /* [12700] "Range" 0..7 */
static int  digx, digrow, digidx, digdir;   /* [12602] [12604] [12606] [12610]  digx==0: no beam */
static int  ex[2], erow[2], eidx[2], estate[2], eanim[2];  /* [12632..] [12642..] [12652..] [12662..] [12622..] */
static unsigned etick = 8353;        /* [12706] */
static int  rp, rx, rrow;            /* [12702] [12570] [12574]  regrow scanner */
static int  lp, lx, lrow;            /* [12704] [12572] [12576]  lava scanner */
static jmp_buf restart_env;          /* the original resets SP and jumps to [1142] */
static int  quit_to_title;

/* ------------------------------------------------------------------ sprites */
static unsigned char pool[9000]; static int poolpos;
static unsigned char tilespr[256][TH];
static const unsigned char *s_digit[10];
static const unsigned char *s_plr_stand, *s_plr_idle1, *s_plr_idle3, *s_climb[2], *s_pl[5], *s_pr[5];
static const unsigned char *s_digl[3], *s_digr[3], *s_el[5], *s_er[5], *s_ec[2], *s_boom[3], *s_beam;
static const unsigned char *s_rg[5];            /* regrow frames indexed by value 1..4 */
static const unsigned char *s_brick10;          /* logo brick (10 rows -> 9) */
static const unsigned char *t_press, *t_key, *t_score, *t_colon, *t_attem, *t_pts, *t_your, *t_rang, *t_e;

/* scale a w-byte wide, hin-row sprite to hout rows; dropped source rows are OR-merged into a neighbour */
static const unsigned char *scl(const unsigned char *src, int w, int hin, int hout)
{
    unsigned char *d = pool + poolpos;
    int j, r, c, a, b;
    for (j = 0; j < hout; j++) {
        a = j * hin / hout;  b = (j + 1) * hin / hout;  if (b <= a) b = a + 1;
        for (c = 0; c < w; c++) {
            unsigned char v = 0;
            for (r = a; r < b; r++) v |= src[r * w + c];
            d[j * w + c] = v;
        }
    }
    poolpos += w * hout;
    return d;
}
#define L1(n)   scl(spr_##n, 1, 16, TH)
#define L2(n)   scl(spr_##n, 2, 16, TH)
static void load_sprites(void)
{
    int i;
    memset(tilespr, 0, sizeof tilespr);
#define T(ch, n) memcpy(tilespr[(unsigned char)(ch)], L1(n), TH)
    T('#', tile_wall);   T('M', tile_brick);   T('{', tile_lava0);  T('|', tile_lava1);
    T('}', tile_lava2);  T('~', tile_lava3);   T('[', tile_ladder_l); T(']', tile_ladder_r);
    T('H', tile_gold);   T('-', tile_dirt);    T(4, tile_regrow4);  T(3, tile_regrow3);
    T(2, tile_regrow2);  T(1, tile_regrow1);   T('(', tile_door_l); T(')', tile_door_r);
    s_rg[1] = tilespr[1]; s_rg[2] = tilespr[2]; s_rg[3] = tilespr[3]; s_rg[4] = tilespr[4];
    s_beam = L1(beam);
    s_digit[0]=L1(digit0); s_digit[1]=L1(digit1); s_digit[2]=L1(digit2); s_digit[3]=L1(digit3); s_digit[4]=L1(digit4);
    s_digit[5]=L1(digit5); s_digit[6]=L1(digit6); s_digit[7]=L1(digit7); s_digit[8]=L1(digit8); s_digit[9]=L1(digit9);
    s_plr_stand = L2(plr_stand); s_plr_idle1 = L2(plr_idle1); s_plr_idle3 = L2(plr_idle3);
    s_climb[0] = L2(plr_climb0); s_climb[1] = L2(plr_climb1);
    s_pl[0]=L2(plr_left0); s_pl[1]=L2(plr_left1); s_pl[2]=L2(plr_left2); s_pl[3]=L2(plr_left3); s_pl[4]=L2(plr_left4);
    s_pr[0]=L2(plr_right0); s_pr[1]=L2(plr_right1); s_pr[2]=L2(plr_right2); s_pr[3]=L2(plr_right3); s_pr[4]=L2(plr_right4);
    s_digr[0]=L2(plr_digr0); s_digr[1]=L2(plr_digr1); s_digr[2]=L2(plr_digr2);
    s_digl[0]=L2(plr_digl0); s_digl[1]=L2(plr_digl1); s_digl[2]=L2(plr_digl2);
    s_ec[0]=L2(enm_climb0); s_ec[1]=L2(enm_climb1);
    s_el[0]=L2(enm_left0); s_el[1]=L2(enm_left1); s_el[2]=L2(enm_left2); s_el[3]=L2(enm_left3); s_el[4]=L2(enm_left4);
    s_er[0]=L2(enm_right0); s_er[1]=L2(enm_right1); s_er[2]=L2(enm_right2); s_er[3]=L2(enm_right3); s_er[4]=L2(enm_right4);
    s_boom[0]=L2(boom0); s_boom[1]=L2(boom1); s_boom[2]=L2(boom2);
    s_brick10 = scl(spr_logo_brick, 1, 10, 9);
    t_press = scl(spr_txt_press,4,16,TH); t_key = scl(spr_txt_key,4,16,TH);
    t_score = scl(spr_txt_score,4,16,TH); t_colon = scl(spr_txt_colon,2,16,TH);
    t_attem = scl(spr_txt_attem,4,16,TH); t_pts = scl(spr_txt_pts,5,16,TH);
    t_your  = scl(spr_txt_your,4,16,TH);  t_rang = scl(spr_txt_rang,4,16,TH); t_e = scl(spr_txt_e,2,16,TH);
    (void)i;
}

/* ------------------------------------------------------------------ drawing primitives */
static void put_tile(int col, int row, int ch) { gfx_put(col, row * TH, tilespr[ch & 255], 1, TH, 0); }
static void put_ovl2(int col, int row, const unsigned char *s) { gfx_put(col, row * TH, s, 2, TH, 1); }
static void put_opq2(int col, int row, const unsigned char *s) { gfx_put(col, row * TH, s, 2, TH, 0); }
/* [5622] redraw the two map tiles under a 2-wide actor */
static void bg2(int col, int row, int idx) { put_tile(col, row, map[idx]); put_tile(col + 1, row, map[idx + 1]); }

#define HUD_X 52
static void put_num(int xcol, int y, unsigned v)           /* [6544] 5 digits, leading zeros */
{
    static const unsigned div[5] = {10000u, 1000u, 100u, 10u, 1u};
    int i, d;
    for (i = 0; i < 5; i++) {
        d = 0; while (v >= div[i]) { v -= div[i]; d++; }
        gfx_put(xcol + i, y, s_digit[d], 1, TH, 0);
    }
}
static void print_score(void) { put_num(HUD_X + 7, 4, score); }
static void print_lives(void) { put_num(HUD_X + 10, 52, (unsigned)lives); }
static void print_range(void) { put_num(HUD_X + 7, 28, (unsigned)range_); }
static void hud_init(void)
{
    gfx_put(HUD_X, 4, t_score, 4, TH, 0);  gfx_put(HUD_X + 4, 4, t_colon, 2, TH, 0);
    gfx_put(HUD_X, 28, t_rang, 4, TH, 0);  gfx_put(HUD_X + 4, 28, t_e, 2, TH, 0);
    gfx_put(HUD_X, 52, t_attem, 4, TH, 0); gfx_put(HUD_X + 4, 52, t_pts, 5, TH, 0);
    print_score(); print_range(); print_lives();
}

static void tick(void)                                     /* [5710] busy-wait */
{
    int ms = (int)(delaycnt / 280u);
    tick_ms(ms < 1 ? 1 : ms);
}
static void exit_game(void) { gfx_shutdown(); exit(0); }
static void check_exit(int k) { if (k == 3) exit_game(); }

/* ------------------------------------------------------------------ level / actors */
static void load_level(void)                               /* [2234] */
{
    int i;
    memcpy(map, level_data[levidx], MN);
    memset(map + MN, 0, 64);
    gold = 0;
    for (i = 0; i < MN; i++) {
        if (map[i] == 'H') gold++;
        put_tile(i % MW, i / MW, map[i]);
    }
    rp = 0; rx = 0; rrow = 0;  lp = 0; lx = 0; lrow = 0;
}
static void enemy_spawn(int e)                             /* [12210] */
{
    estate[e] = 0;
    ex[e] = eidx[e] = e ? 30 : 15;  erow[e] = 0;
    gfx_put(ex[e], 0, s_ec[0], 2, TH, 1);
}
static void init_actors(void)                              /* [12136] */
{
    px = 1; prow = 14; pidx = 14 * MW + 1;
    put_ovl2(px, prow, s_plr_stand);
    enemy_spawn(0); enemy_spawn(1);
}
static void next_level(void)                               /* [7106] */
{
    levidx++; if (levidx >= NUM_LEVELS) levidx = 0;
    longjmp(restart_env, 1);
}
static void pickup(void) { score += 13; gold--; print_score(); }   /* [3546] */

static void stand(void)                                    /* [7600] */
{
    lastkey = KEY_IDLE;
    bg2(px, prow, pidx);
    put_ovl2(px, prow, s_plr_stand);
}

/* ------------------------------------------------------------------ background scanners */
static void regrow_scan(void)                              /* [7644] 15 cells per frame */
{
    int i, v;
    for (i = 0; i < 15; i++) {
        v = (signed char)map[rp];
        if (v <= 4) {
            map[rp]--; v--;
            if (v <= 0) { map[rp] = '-'; v = '-'; }
            put_tile(rx, rrow, v);
        }
        rp++; rx++;
        if (rx >= MW) { rx = 0; rrow++; }
        if (rp >= MN) { rx = 0; rrow = 0; rp = 0; }
    }
}
static int lava_flow(int v)                                /* [10222] returns new value of current cell */
{
    unsigned char below = map[lp + MW];
    if (below <= ' ' || below >= LAVA) {                   /* flow down */
        map[lp + MW] = (unsigned char)v;
        put_tile(lx, lrow + 1, v);
        map[lp] = ' ';
        return ' ';
    }
    if (map[lp - 1] <= ' ') {                              /* else flow left */
        map[lp - 1] = (unsigned char)v;
        put_tile(lx - 1, lrow, v);
        map[lp] = ' ';
        return ' ';
    }
    return v;
}
static void lava_scan(void)                                /* [10030] 400 cells per frame */
{
    int i, v;
    for (i = 0; i < 400; i++) {
        v = (signed char)map[lp];
        if (v >= LAVA) {
            map[lp]++; v++;
            if (v > '~') { map[lp] = LAVA; v = LAVA; }
            v = lava_flow(v);
            put_tile(lx, lrow, v);
        }
        lp++; lx++;
        if (lx >= MW) { lx = 0; lrow++; }
        if (lp >= MN) { lx = 0; lrow = 0; lp = 0; }
    }
}

/* ------------------------------------------------------------------ digging */
static void erase_beam(void) { put_tile(digx, digrow, map[digidx]); }            /* [3516] */
static void crumble(int x, int row)                         /* [2654] three frames, then wall becomes phase 4 */
{
    put_tile(x, row, 2); tick();
    put_tile(x, row, 3); tick();
    put_tile(x, row, 4);
}
static void dig_pose(void)                                  /* [3010] */
{
    const unsigned char **f = (digdir == 1) ? s_digr : s_digl;
    bg2(px, prow, pidx);
    put_ovl2(px, prow, f[0]); tick(); bg2(px, prow, pidx);
    put_ovl2(px, prow, f[1]); tick(); bg2(px, prow, pidx);
    put_ovl2(px, prow, f[2]);
}
static void dig_start(int t)                                /* [2610] */
{
    if (map[t] == '#') { digx = 0; return; }
    dig_pose();
    if (map[t] == '-') {
        map[t] = 4;
        crumble(digx, digrow);
        digx = 0;
    } else
        gfx_put(digx, digrow * TH, s_beam, 1, TH, 1);
}
static void dig(int key)                                    /* [2462] any key but 7 digs right */
{
    int t;
    if (digx) return;
    digrow = prow;
    if (key == '7') { digdir = -1; digx = px - 1; t = pidx - 1; }
    else            { digdir =  1; digx = px + 2; t = pidx + 2; }
    dig_start(t);
    digidx = t;
}
static void beam_update(void)                               /* [3244] */
{
    int t;
    if (!digx) return;
    t = digidx + digdir;
    if (map[t] == '#') { erase_beam(); digx = 0; return; }
    if (map[t] == '-') {
        erase_beam();
        digx += digdir; map[t] = 4;
        crumble(digx, digrow);
        digx = 0;
        return;
    }
    erase_beam();
    digx += digdir; digidx = t;
    gfx_put(digx, digrow * TH, s_beam, 1, TH, 1);
}

/* ------------------------------------------------------------------ player moves */
static void do_left(int key)                                /* [3566] */
{
    lastkey = key;
    if (map[pidx - 1] == 'H')       { map[pidx - 1] = ' '; pickup(); }
    else if (map[pidx - 1] == '-' || map[pidx - 1] == '#') { stand(); return; }
    bg2(px, prow, pidx);
    px--; pidx--;
    put_ovl2(px, prow, s_pl[anim]);
}
static void do_right(int key)                               /* [3720] */
{
    lastkey = key;
    if (map[pidx + 2] == 'H')       { map[pidx + 2] = ' '; pickup(); }
    else if (map[pidx + 2] == '-' || map[pidx + 2] == '#') { stand(); return; }
    bg2(px, prow, pidx);
    px++; pidx++;
    put_ovl2(px, prow, s_pr[anim]);
}
static int head_blocked(const unsigned char *r4)            /* [4350] */
{
    unsigned char a = r4[-MW], b = r4[-MW + 1];
    return a == 'M' || b == 'M' || a == '#' || b == '#' || a == '-' || b == '-';
}
static void do_up(int key)                                  /* [4052] */
{
    jumpflag = 64; lastkey = KEY_STOP; movecnt++;
    if (map[pidx] == '[') { }
    else if (map[pidx + 1] == '[') do_right(key);
    else if (map[pidx] == ']') do_left(key);
    else { stand(); return; }
    if (head_blocked(map + pidx)) { if (!jumpflag) stand(); return; }
    if (prow <= 1 && gold) { lastkey = KEY_STOP; return; }  /* exit needs all gold */
    bg2(px, prow, pidx);
    prow--; pidx -= MW;
    put_ovl2(px, prow, s_climb[(movecnt & 1) ? 1 : 0]);
    if (prow <= 0) {                                        /* reached the door row: level done */
        score += 100; print_score();
        lives++;      print_lives();
        next_level();
    }
    lastkey = KEY_STOP;
}
static void move_down_one(void)                             /* [4572] */
{
    bg2(px, prow, pidx);
    prow++; pidx += MW;
    put_ovl2(px, prow, s_climb[(movecnt & 1) ? 0 : 1]);
    lastkey = KEY_STOP;
}
static void do_down(int key)                                /* [4450] */
{
    const unsigned char *r4;
    lastkey = KEY_STOP; movecnt++;
    r4 = map + pidx + MW;
    if (r4[0] == '[') { }
    else if (r4[1] == '[') do_right(key);
    else if (r4[0] == ']') do_left(key);
    else if (!(r4[0] <= ' ' && r4[1] <= ' ')) {
        if (r4[0] < LAVA || r4[1] < LAVA) { stand(); return; }
    }
    move_down_one();
}
static void do_idle(void)                                   /* [7302] 4-frame blink cycle */
{
    const unsigned char *s;
    idle_timer++;
    if (idle_state == 0)      { idle_state = 1; s = s_plr_idle1; }
    else if (idle_state == 1) { idle_state = 2; s = s_plr_stand; }
    else if (idle_state == 2) { idle_state = 3; s = s_plr_idle3; }
    else                      { idle_state = 0; s = s_plr_stand; }
    idle_timer = 0;
    bg2(px, prow, pidx);
    put_ovl2(px, prow, s);
}

/* ------------------------------------------------------------------ death */
static void aux_frame(void) { tick(); lava_scan(); beam_update(); }         /* [5604] */
static void enemies(void);
static void die_in_lava_fall(void)                          /* [5226] fell onto lava */
{
    lives--; print_lives();
    bg2(px, prow, pidx);
    prow++; pidx += MW;                                     /* [5446] explosion happens in the lava cell */
    {   int i;
        for (i = 0; i < 6; i++) {
            put_opq2(px, prow, s_boom[0]); enemies(); aux_frame();
            put_opq2(px, prow, s_boom[1]); enemies(); aux_frame();
            put_opq2(px, prow, s_boom[2]); enemies(); aux_frame();
        }
    }
    longjmp(restart_env, 1);
}
static void die_inside_lava(void)                           /* [4742] standing in lava (lava flowed onto us) */
{
    int i;
    bg2(px, prow - 1, pidx - MW);
    for (i = 0; i < 6; i++) {
        put_opq2(px, prow, s_boom[0]); enemies(); aux_frame();
        put_opq2(px, prow, s_boom[1]); enemies(); aux_frame();
        put_opq2(px, prow, s_boom[2]); enemies(); aux_frame();
    }
    longjmp(restart_env, 1);
}

/* ------------------------------------------------------------------ gravity */
static int supported(const unsigned char *r4)               /* [5020..5134] */
{
    unsigned char b0 = r4[MW], b1 = r4[MW + 1];
    if (b0 > ' ' && b0 < LAVA && b0 != 'H') return 1;
    if (b1 <= ' ' || b1 >= LAVA || b1 == 'H') return 0;
    return 1;
}
static void physics(void)                                   /* [4714] */
{
    unsigned char *r4 = map + pidx;
    int k;
    if (r4[0] >= LAVA && r4[1] >= LAVA) die_inside_lava();
    if (r4[0] == 'H')      { r4[0] = ' '; pickup(); }
    else if (r4[1] == 'H') { r4[1] = ' '; pickup(); }
    if (r4[0] == '[' || r4[0] == ']') return;
    if (supported(r4)) return;
    for (;;) {                                              /* [5136] falling, one row per iteration */
        k = key_poll();
        check_exit(k);
        if (k >= '7' && k <= '9') dig(k);
        r4 = map + pidx + MW;
        if (r4[0] >= LAVA && r4[1] >= LAVA) die_in_lava_fall();
        if (r4[0] == 'H') { r4[0] = ' '; pickup(); }
        if (r4[1] == 'H') { r4[1] = ' '; pickup(); }
        if (!(r4[0] <= ' ' || r4[0] == 'M' || r4[0] >= LAVA)) { stand(); return; }
        if (!(r4[1] <= ' ' || r4[1] == 'M' || r4[1] >= LAVA)) { stand(); return; }
        move_down_one();
        beam_update(); enemies(); regrow_scan(); lava_scan();
        movecnt++;
        tick();
    }
}

/* ------------------------------------------------------------------ enemies */
static void enemy_erase(int e) { bg2(ex[e], erow[e], eidx[e]); }
static void enemy_draw(int e, const unsigned char *s) { put_ovl2(ex[e], erow[e], s); }
static void kill_player(int e)                              /* [10536] */
{
    int i;
    lives--; print_lives();
    enemy_erase(e);
    for (i = 0; i < 6; i++) {
        bg2(px, prow, pidx); put_ovl2(px, prow, s_ec[0]); aux_frame();
        bg2(px, prow, pidx); put_ovl2(px, prow, s_ec[1]); aux_frame();
    }
    longjmp(restart_env, 1);
}
static void enemy_left(int e)                               /* [11100] */
{
    unsigned char c = map[eidx[e] - 1];
    if (c == '-' || c == '#') return;
    enemy_erase(e); ex[e]--; eidx[e]--;
    enemy_draw(e, s_el[eanim[e]]);
}
static void enemy_right(int e)                              /* [11234] */
{
    unsigned char c = map[eidx[e] + 2];
    if (c == '-' || c == '#') return;
    enemy_erase(e); ex[e]++; eidx[e]++;
    enemy_draw(e, s_er[eanim[e]]);
}
static void enemy_up(int e)                                 /* [11370] */
{
    const unsigned char *r4 = map + eidx[e];
    jumpflag = 0;
    if (!(r4[0] == '[' || r4[1] == ']')) return;
    if (head_blocked(r4)) { if (!jumpflag) stand(); return; }   /* the original resets the PLAYER pose here */
    enemy_erase(e); erow[e]--; eidx[e] -= MW;
    enemy_draw(e, s_ec[(eanim[e] & 1) ? 1 : 0]);
}
static int enemy_down(int e)                                /* [11566] returns 1 if it moved down */
{
    const unsigned char *r4 = map + eidx[e] + MW;
    unsigned char b0 = r4[0], b1 = r4[1];
    int go = 0;
    if (b0 == '[' || b1 == ']' || b0 == 'H' || b1 == 'H') go = 1;
    else if (estate[e] && b0 == 'M' && b1 == 'M') go = 1;
    else if (b0 <= ' ' && b1 <= ' ') go = 1;
    else {
        if (b0 < LAVA || b1 < LAVA) return 0;
        enemy_erase(e); enemy_spawn(e);                     /* both cells lava: dies, respawns on top */
        return 0;
    }
    if (go) {
        enemy_erase(e); erow[e]++; eidx[e] += MW;
        enemy_draw(e, s_ec[(eanim[e] & 1) ? 0 : 1]);
        return 1;
    }
    return 0;
}
static int enemy_pre(int e)                                 /* [10724] returns 1 if enemy fell (turn used) */
{
    const unsigned char *r4;
    if (ex[e] + 1 >= px && ex[e] - 1 <= px && erow[e] == prow) kill_player(e);   /* tst -(r4) steps by 2 */
    r4 = map + eidx[e];
    if (r4[0] == '[' || r4[1] == ']') { estate[e] = 0; return 0; }
    if (r4[0] >= LAVA && r4[1] >= LAVA) { enemy_erase(e); enemy_spawn(e); return 0; }
    r4 += MW;
    if (r4[0] == '[' || r4[1] == ']') { estate[e] = 0; return 0; }
    if (enemy_down(e)) { estate[e]++; return 1; }
    estate[e] = 0; return 0;
}
static void enemies(void)                                   /* [10364] one enemy per frame, alternating */
{
    int e;
    etick++;
    e = (etick & 1) ? 0 : 1;
    if (++eanim[e] >= 5) eanim[e] = 0;
    if (enemy_pre(e)) return;
    if (ex[e] != px) { if (ex[e] > px) enemy_left(e); else enemy_right(e); }
    if (erow[e] == prow) {
        if (ex[e] + 1 < px) return;
        if (ex[e] - 1 > px) return;
        kill_player(e);
    } else if (erow[e] > prow) enemy_up(e);
    else enemy_down(e);
}

/* ------------------------------------------------------------------ title / setup screens */
#ifdef LAND_TRACE
extern void trace_state(void);
#endif
static void draw_logo(void)                                 /* [1174] big letters made of bricks */
{
    static const int xs[5] = {4, 13, 22, 30, 38};
    int l, r, b;
    for (l = 0; l < 5; l++)
        for (r = 0; r < 16; r++)
            for (b = 0; b < 8; b++)
                if (logo_glyph[l][r] & (0x80 >> b))
                    gfx_put(xs[l] + b, 36 + r * 8, s_brick10, 1, 9, 0);
}
static int title(void)                                      /* returns 0 on start */
{
    int k, blink = 0; long t;
    for (;;) {
        gfx_cls();
        draw_logo();
        gfx_put(19, 10, t_press, 4, TH, 0);
        gfx_put(24, 10, t_key, 4, TH, 0);
        for (t = 0; ; t += 20) {                            /* attract: invert screen now and then */
            k = key_wait(20);
            if (k >= 0) break;
            if (t >= 600) { gfx_invert(); blink ^= 1; t = 0; }
        }
        if (blink) gfx_invert();
        blink = 0;
        check_exit(k);
        /* "Your Range:" page [1462] */
        {   int i;
            gfx_cls();
            for (i = 0; i < MW - 1; i++) { put_tile(i, 0, '#'); put_tile(i, 15, '#'); }
            for (i = 0; i < 16; i++)     { put_tile(0, i, '#'); put_tile(MW - 1, i, '#'); }
            put_tile(MW - 1, 0, '#'); put_tile(MW - 1, 15, '#');
            gfx_put(19, 90, t_your, 4, TH, 0);
            gfx_put(24, 90, t_rang, 4, TH, 0);
            gfx_put(28, 90, t_e, 2, TH, 0);
        }
        for (;;) {
            k = key_wait(8000L);
            if (k < 0) break;                               /* timeout: back to title */
            check_exit(k);
            if (k == ' ' || k == 13) return 0;
            if (k >= '0' && k <= '7') {
                range_ = k - '0';
                delaycnt = ((unsigned)range_ << 12) + 1u;
                return 0;
            }
        }
    }
}

/* ------------------------------------------------------------------ main loop */
#ifdef LAND_TRACE
void trace_state(void)
{
    unsigned long h = 0; int i;
    for (i = 0; i < MN; i++) h += (unsigned long)map[i] * (unsigned long)(i + 1);
    printf("T lev=%d px=%d row=%d idx=%d lives=%d score=%u gold=%d lk=%d mc=%u dx=%d an=%d et=%u "
           "e0=%d,%d,%d,%d,%d e1=%d,%d,%d,%d,%d map=%lu\n",
           levidx, px, prow, pidx, lives, score, gold, lastkey & 255, movecnt & 0xFFFF, digx, anim, etick & 0xFFFF,
           ex[0], erow[0], eidx[0], estate[0], eanim[0], ex[1], erow[1], eidx[1], estate[1], eanim[1], h & 0xFFFFFFFFUL);
}
#endif
static void handle_key(int k)
{
    switch (k) {
    case KEY_STOP: break;
    case KEY_IDLE: do_idle(); break;
    case 0x0C: if (delaycnt > 512u) delaycnt -= 512u; break;
    case 0x1B: stand(); break;
    case '8': case 0x1C: do_up(k); break;
    case '5': case 0x1D: case 0x08: do_down(k); break;
    case '6': case 0x19: do_right(k); break;
    case '4': case 0x1A: do_left(k); break;
    case ';': next_level(); break;
    default: dig(k); break;
    }
}
void game_init(void)
{
    load_sprites();
    delaycnt = 0x3000u; range_ = 3;                         /* [1010] [1016] defaults */
}
void new_game(void)                                         /* [1052] */
{
    anim = 0; eanim[0] = eanim[1] = 0;
    lives = 20; score = 0;
    levidx = 0;
}
void play(void)                                             /* [1110]..[2054] */
{
    int k;
    quit_to_title = 0;
    gfx_cls();
    hud_init();
    setjmp(restart_env);                                    /* [1142]: death / next level re-enter here */
    lastkey = KEY_IDLE; digx = 0;
    load_level();
    init_actors();
    for (;;) {                                              /* [2054] */
#ifdef LAND_TRACE
        trace_state();
#endif
        if (++anim >= 5) anim = 0;
        tick();
        k = key_poll();
        if (k < 0) k = lastkey;
#ifdef LAND_TRACE
        { extern int host_script_done; if (host_script_done) return; }
#endif
        check_exit(k);
        if (k == 'Q') return;
        handle_key(k);
        regrow_scan();
        lava_scan();
        physics();
        enemies();
        beam_update();
        if (lives <= 0) return;
    }
}
#ifndef LAND_TRACE
int main(void)
{
    gfx_init();
    game_init();
    for (;;) {
        new_game();
        title();
        play();
    }
}
#endif
