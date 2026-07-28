/* ============================================================================
 * FROGGER NEO (Coleco-tabletop / VFD style) - ATOMIC ENGINE
 * Studio So Not Kansai  --  underscore42
 *
 * Clean-room rebuild of the 1982 Coleco Frogger tabletop *feel*: glowing
 * segments on black, fixed 8-column grid, whole-cell "atomic" motion.
 * Original code + art (not the Konami ROM). Built from the HTML prototype
 * and frogger_data.h spec.
 *
 * DISPLAY: 160x152, fixed (no scroll). 8 game columns x 16px = 128px
 * playfield centred in tile cols 2..17; cols 0-1 / 18-19 black bezel.
 * Each lane = 1 tile row (8px); objects are 16x8 VFD bars drawn as BG tiles;
 * frog/snake/fly are sprites. Board centred vertically -> black VFD bezel.
 *
 * cc900 C89: declarations at block start; no ternaries; unsigned math with
 * u-literals; SetSprite only; FillScreen(' ') not ClearScreen; main.c first.
 * ==========================================================================*/
#define CARTHDR_IMPL
#include "carthdr.h"
#include "ngpc.h"
#include "library.h"
#include "fg_tiles.h"

/* ---- input (active-HIGH, mask 0x7F) ---- */
#define K_UP    0x01u
#define K_DOWN  0x02u
#define K_LEFT  0x04u
#define K_RIGHT 0x08u
#define K_A     0x10u
#define K_B     0x20u
#define PAD_MASK 0x7Fu

/* ---- geometry ---- */
#define COLS        8
#define PF_TX0      2           /* first playfield tile col */
#define PF_PX0      16u         /* first playfield pixel x  */
#define COL_PX      16u         /* pixels per game column   */
#define TR_HEDGE    4           /* hedge cap tile row       */
#define TR_HOME     5           /* logical row 0 draws here */
/* logical row L (0=home..10=start) draws at tile row (TR_HOME + L) */
#define LR_HOME     0
#define LR_SIDEWALK 5
#define LR_START    10
#define NLR         11

/* ---- palettes ---- */
#define PAL_AQUA    0           /* SCR_2: water, turtles, sidewalk, cyan cars */
#define PAL_BLUE    1           /* SCR_2: hedge, home boxes                    */
#define PAL_GREEN   2           /* SCR_2: bank, seated home frog               */
#define PAL_RED     3           /* SCR_2: logs, red cars, blocked, snake bg    */
#define PAL_ADIM    4           /* SCR_2: dim aqua (diving turtles)            */
#define HP_AQUA     0           /* SCR_1: HUD aqua text/digits                 */
#define HP_GREEN    1           /* SCR_1: time bar                             */
#define HP_RED      2           /* SCR_1: low-time bar                         */
#define SP_FROG     0           /* sprite: green frog                          */
#define SP_SNAKE    1           /* sprite: red snake                           */
#define SP_FLY      2           /* sprite: green fly                           */

/* ---- objects ---- */
#define OBJ_NONE  0
#define OBJ_LOG   1
#define OBJ_TURT  2
#define OBJ_CAR   3

/* ---- hazard lanes (8): index -> logical row [1,2,3,4,6,7,8,9] ---- */
#define NLANE 8
static const u8  ln_lr[NLANE]   = {1,2,3,4,6,7,8,9};
static const u8  ln_dirR[NLANE] = {1,0,1,0,0,1,1,0};   /* 1=right,0=left */
static const u8  ln_obj[NLANE]  = {OBJ_LOG,OBJ_TURT,OBJ_LOG,OBJ_TURT,
                                   OBJ_CAR,OBJ_CAR,OBJ_CAR,OBJ_CAR};
static const u16 ln_ms[NLANE]   = {700,600,740,540,500,620,440,560};
static const u8  ln_base[NLANE] = {0x67,0xDB,0xBB,0xB6,0x41,0x82,0x41,0x82};
static const u8  ln_pal[NLANE]  = {PAL_RED,PAL_AQUA,PAL_RED,PAL_AQUA,
                                   PAL_RED,PAL_AQUA,PAL_RED,PAL_AQUA};
/* which lanes dive (turtles): lane 1 and 3 */
#define LANE_IS_TURT(i) ((i)==1u||(i)==3u)

/* dive cycle (frames @60Hz): up 5.0s, blink 1.3s, down 2.4s */
#define DIVE_UP    300u
#define DIVE_BLINK 78u
#define DIVE_DOWN  144u
#define DIVE_CYC   522u

/* ---- homes ---- */
#define NBAY 6
/* bay left tile col for drawing (bays 0 and 3 are 2-col wide) */
static const u8 bay_tx[NBAY] = {2,6,8,10,14,16};

/* ---- skills / scoring ---- */
#define S1_BASE 72u
#define S1_RAMP 7u
#define S1_T0   38u
#define S1_TMIN 28u
#define S2_BASE 130u
#define S2_RAMP 12u
#define S2_T0   30u
#define S2_TMIN 20u
#define TIME_UNITS 24u
#define MAX_LIVES  3u

/* ---- states ---- */
#define GS_TITLE 0
#define GS_PLAY  1
#define GS_CLEAR 2
#define GS_OVER  3

/* ---- globals ---- */
static u8  g_state;
static u8  g_skill;         /* 1 or 2 */
static u8  g_round;
static u16 g_score, g_best;
static u8  g_lives;
static u8  g_bonus_given;
static u8  g_pad, g_pad_prev, g_press;

static u8  ln_mask[NLANE];
static u16 ln_acc[NLANE];
static u16 ln_thr[NLANE];   /* step threshold in frames */
static u8  ln_dirty[NLANE];
static u16 dive_clk[NLANE]; /* only turtle lanes used */

static u8  g_open;          /* bit b = bay b open      */
static u8  g_filled;        /* bit b = bay b filled    */
static u8  g_fly_active, g_fly_bay;
static u16 g_fly_timer;

static u8  g_snake_on, g_snake_col, g_snake_dirR;
static u16 g_snake_warn, g_snake_acc, g_snake_thr;

static u16 g_time, g_time_max;   /* frames */
static u8  g_units_prev;

static u8  g_fcol, g_flr;   /* frog column, logical row */
static u8  g_best_lr;       /* highest (lowest number) reached this life */
static u8  g_clear_t;

/* ---- helpers ---- */
static u8 rol8(u8 m) { return (u8)(((m<<1)|(m>>7))); }
static u8 ror8(u8 m) { return (u8)(((m>>1)|(m<<7))); }
static u8 bay_of(u8 col) { return (u8)(((u16)col*6u)>>3); }

static u8 mul100(void) {
    u16 base, ramp, v;
    if (g_skill==2u) { base=S2_BASE; ramp=S2_RAMP; }
    else             { base=S1_BASE; ramp=S1_RAMP; }
    v = (u16)(base * (u16)(100u + (u16)(g_round-1u)*ramp) / 100u);
    if (v < 30u) v = 30u;
    return (u8)v;
}

static u8 dive_state(u8 i) {
    /* 0=up(safe) 1=blink(safe) 2=down(unsafe) */
    u16 t;
    if (!LANE_IS_TURT(i)) return 0u;
    t = (u16)(dive_clk[i] % DIVE_CYC);
    if (t < DIVE_UP) return 0u;
    if (t < (u16)(DIVE_UP+DIVE_BLINK)) return 1u;
    return 2u;
}

static u8 cell_solid(u8 i, u8 col) {
    /* is lane i occupied at col and (if turtle) not submerged */
    if (col >= COLS) return 0u;
    if (!((ln_mask[i]>>col)&1u)) return 0u;
    if (ln_obj[i]==OBJ_TURT && dive_state(i)==2u) return 0u;
    return 1u;
}

static u8 lane_index_for_lr(u8 lr) {
    u8 i;
    for (i=0;i<NLANE;i++) if (ln_lr[i]==lr) return i;
    return 0xFFu;
}

static u8 homes_done(void) {
    u8 b;
    for (b=0;b<NBAY;b++)
        if ((g_open>>b&1u) && !((g_filled>>b)&1u)) return 0u;
    return 1u;
}

/* ---- sound (stubbed; wire ameliandev driver later) ---- */
static void sfx(u8 id) { (void)id; }
#define SFX_HOP 0
#define SFX_HOME 1
#define SFX_DIE 2
#define SFX_CLEAR 3
#define SFX_BONUS 4
#define SFX_FLY 5
#define SFX_SIREN 6
static void draw_over(void);  /* forward: die() needs it */

/* ---- drawing ---- */
static u8 col_tx(u8 col) { return (u8)(PF_TX0 + col*2u); }
static u8 lr_tr(u8 lr)   { return (u8)(TR_HOME + lr); }

static void put_cell(u8 lr, u8 col, u16 tL, u16 tR, u8 pal) {
    u8 tx = col_tx(col), ty = lr_tr(lr);
    PutTile(SCR_2_PLANE, pal, tx,        ty, tL);
    PutTile(SCR_2_PLANE, pal, (u8)(tx+1),ty, tR);
}
static void put_empty(u8 lr, u8 col, u16 tile, u8 pal) {
    u8 tx = col_tx(col), ty = lr_tr(lr);
    PutTile(SCR_2_PLANE, pal, tx,        ty, tile);
    PutTile(SCR_2_PLANE, pal, (u8)(tx+1),ty, tile);
}

static void draw_lane(u8 i) {
    u8 col, pal, st;
    u16 tL, tR;
    u8 empty_tile, empty_pal;
    u8 lr = ln_lr[i];

    if (ln_obj[i]==OBJ_CAR) { empty_tile=T_BLANK; empty_pal=PAL_AQUA; }
    else                    { empty_tile=T_WATER; empty_pal=PAL_AQUA; }

    pal = ln_pal[i];
    st = dive_state(i);
    for (col=0; col<COLS; col++) {
        if ((ln_mask[i]>>col)&1u) {
            if (ln_obj[i]==OBJ_LOG)      { tL=T_LOG_L;  tR=T_LOG_R;  }
            else if (ln_obj[i]==OBJ_CAR) { tL=T_CAR_L;  tR=T_CAR_R;  }
            else                         { tL=T_TURT_L; tR=T_TURT_R; }
            if (ln_obj[i]==OBJ_TURT && st==2u) put_cell(lr,col,tL,tR,PAL_ADIM);
            else                               put_cell(lr,col,tL,tR,pal);
        } else {
            put_empty(lr,col,empty_tile,empty_pal);
        }
    }
}

static void draw_hedge(void) {
    u8 tx;
    for (tx=PF_TX0; tx<(u8)(PF_TX0+16u); tx++)
        PutTile(SCR_2_PLANE, PAL_BLUE, tx, TR_HEDGE, T_HEDGE);
}

static void draw_homes(void) {
    u8 b, tx;
    for (b=0;b<NBAY;b++) {
        tx = bay_tx[b];
        if (!((g_open>>b)&1u)) {
            PutTile(SCR_2_PLANE, PAL_RED, tx,        TR_HOME, T_HBLOCK_L);
            PutTile(SCR_2_PLANE, PAL_RED, (u8)(tx+1),TR_HOME, T_HBLOCK_R);
        } else if ((g_filled>>b)&1u) {
            PutTile(SCR_2_PLANE, PAL_GREEN, tx,        TR_HOME, T_HFROG_L);
            PutTile(SCR_2_PLANE, PAL_GREEN, (u8)(tx+1),TR_HOME, T_HFROG_R);
        } else {
            PutTile(SCR_2_PLANE, PAL_BLUE, tx,        TR_HOME, T_HOPEN_L);
            PutTile(SCR_2_PLANE, PAL_BLUE, (u8)(tx+1),TR_HOME, T_HOPEN_R);
        }
    }
}

static void draw_static_rows(void) {
    u8 col;
    /* sidewalk (logical row 5) */
    for (col=0;col<COLS;col++) put_empty(LR_SIDEWALK,col,T_SIDEWALK,PAL_AQUA);
    /* start bank (logical row 10) */
    for (col=0;col<COLS;col++) put_empty(LR_START,col,T_BANK,PAL_GREEN);
}

static void draw_frog(void) {
    u8 x, y;
    x = (u8)(PF_PX0 + (u16)g_fcol*COL_PX);
    y = (u8)((u16)lr_tr(g_flr)*8u - 4u);
    SetSprite(SP_FROG+0, T_FROG_TL, 0, x,        y,        SP_FROG);
    SetSprite(SP_FROG+1, T_FROG_TR, 0, (u8)(x+8),y,        SP_FROG);
    SetSprite(SP_FROG+2, T_FROG_BL, 0, x,        (u8)(y+8),SP_FROG);
    SetSprite(SP_FROG+3, T_FROG_BR, 0, (u8)(x+8),(u8)(y+8),SP_FROG);
}

static void draw_snake(void) {
    u8 x, y, hide;
    if (!g_snake_on) { UnsetSprite(4); UnsetSprite(5); return; }
    /* blink during warning */
    hide = 0u;
    if (g_snake_warn>0u && ((g_snake_warn>>2)&1u)) hide=1u;
    if (hide) { UnsetSprite(4); UnsetSprite(5); return; }
    x = (u8)(PF_PX0 + (u16)g_snake_col*COL_PX);
    y = (u8)((u16)lr_tr(LR_SIDEWALK)*8u);
    SetSprite(4, T_SNAKE_L, 0, x,        y, SP_SNAKE);
    SetSprite(5, T_SNAKE_R, 0, (u8)(x+8),y, SP_SNAKE);
}

static void draw_fly(void) {
    u8 tx, x, y;
    if (!g_fly_active) { UnsetSprite(6); return; }
    tx = bay_tx[g_fly_bay];
    x = (u8)((u16)tx*8u + 4u);
    y = (u8)((u16)TR_HOME*8u);
    SetSprite(6, T_FLY, 0, x, y, SP_FLY);
}

static void draw_score(void) {
    char b[6];
    b[0]=(u8)('0'+(g_score/10000u)%10u);
    b[1]=(u8)('0'+(g_score/1000u)%10u);
    b[2]=(u8)('0'+(g_score/100u)%10u);
    b[3]=(u8)('0'+(g_score/10u)%10u);
    b[4]=(u8)('0'+g_score%10u); b[5]=0;
    PrintString(SCR_1_PLANE, HP_AQUA, 0, 0, b);
}

static void draw_reserve(void) {
    u8 i, n;
    UnsetSprite(7); UnsetSprite(8);
    n = 0u;
    if (g_lives>1u) n=(u8)(g_lives-1u);
    if (n>2u) n=2u;
    for (i=0;i<n;i++)
        SetSprite((u8)(7+i), T_MINIFROG, 0, (u8)(144u+i*10u), 0u, SP_FROG);
}

static void draw_timebar(void) {
    u8 i, lit, pal;
    u16 units;
    char sp[2];
    units = (u16)((u32)g_time*TIME_UNITS/(u32)g_time_max);
    if (g_time>0u && units==0u) units=1u;
    lit = (u8)units;
    pal = HP_GREEN;
    if (units <= (u16)(TIME_UNITS*28u/100u)) pal = HP_RED;
    sp[1]=0;
    for (i=0;i<20u;i++) {
        if (i < lit) sp[0]='=';
        else         sp[0]=' ';
        PutTile(SCR_1_PLANE, pal, i, 18, (u16)sp[0]);
    }
}

/* ---- round / life setup ---- */
static void arm_snake(void) {
    u8 en;
    en = 0u;
    if (g_skill==2u || g_round>=2u) en=1u;
    if (en) {
        g_snake_on=1u; g_snake_warn=84u; g_snake_acc=0u;
        if (QRandom()&1u) { g_snake_col=0u; g_snake_dirR=1u; }
        else              { g_snake_col=(u8)(COLS-1u); g_snake_dirR=0u; }
        /* threshold frames from ms with mild per-round speed-up */
        {
            u16 base_ms, thr;
            if (g_skill==2u) base_ms=300u; else base_ms=400u;
            thr = (u16)(base_ms*6u/100u);
            thr = (u16)(thr*100u/(u16)(100u+(u16)(g_round-1u)*8u));
            if (thr<4u) thr=4u;
            g_snake_thr=thr;
        }
    } else { g_snake_on=0u; g_snake_warn=0u; }
}

static void reset_frog(void) {
    g_fcol=(u8)(COLS/2u); g_flr=LR_START; g_best_lr=LR_START;
}

static void soft_reset(void) {
    reset_frog();
    g_time=g_time_max;
    arm_snake();
}

static u16 round_time_frames(void) {
    u16 t0, tmin, sec;
    if (g_skill==2u) { t0=S2_T0; tmin=S2_TMIN; }
    else             { t0=S1_T0; tmin=S1_TMIN; }
    if ((u16)((g_round-1u)*2u) >= (u16)(t0-tmin)) sec=tmin;
    else sec=(u16)(t0-(u16)(g_round-1u)*2u);
    return (u16)(sec*60u);
}

static void new_round(void) {
    u8 i;
    if (g_skill==2u) g_open=0x3Fu; else g_open=0x1Eu; /* skill1 inner four */
    g_filled=0u;
    g_fly_active=0u; g_fly_bay=0u;
    g_fly_timer=(u16)(180u + (QRandom()%240u));
    g_time_max=round_time_frames(); g_time=g_time_max; g_units_prev=TIME_UNITS;
    for (i=0;i<NLANE;i++) {
        u8 rot, k;
        ln_mask[i]=ln_base[i];
        rot=(u8)(QRandom()%COLS);
        for (k=0;k<rot;k++) {
            if (ln_dirR[i]) ln_mask[i]=rol8(ln_mask[i]);
            else            ln_mask[i]=ror8(ln_mask[i]);
        }
        ln_thr[i]=(u16)(ln_ms[i]*6u/(u16)mul100());
        if (ln_thr[i]<3u) ln_thr[i]=3u;
        ln_acc[i]=(u16)(QRandom()%ln_thr[i]);
        ln_dirty[i]=1u;
        if (LANE_IS_TURT(i)) dive_clk[i]=(u16)(QRandom()%DIVE_CYC);
    }
    reset_frog();
    arm_snake();
}

static void draw_board_full(void) {
    u8 i;
    FillScreen(SCR_2_PLANE, T_BLANK, PAL_AQUA);
    FillScreen(SCR_1_PLANE, ' ', HP_AQUA);
    draw_hedge();
    draw_homes();
    draw_static_rows();
    for (i=0;i<NLANE;i++) { draw_lane(i); ln_dirty[i]=0u; }
    draw_score();
    draw_reserve();
    draw_timebar();
}

static void start_game(u8 sk) {
    u8 j;
    g_skill=sk; g_round=1u; g_score=0u; g_lives=MAX_LIVES; g_bonus_given=0u;
    for (j=0;j<24u;j++) UnsetSprite(j);
    new_round();
    draw_board_full();
    g_state=GS_PLAY;
}

static void add_score(u16 n) {
    g_score += n;
    if (g_score>g_best) g_best=g_score;
    if (!g_bonus_given && g_score>=5000u) {
        g_bonus_given=1u;
        if (g_lives<MAX_LIVES) { g_lives++; sfx(SFX_BONUS); draw_reserve(); }
    }
}

static void die(void) {
    sfx(SFX_DIE);
    if (g_lives>0u) g_lives--;
    draw_reserve();
    if (g_lives==0u) { g_state=GS_OVER; draw_over(); }
    else { soft_reset(); }
}

static u16 units_left(void) {
    u16 u;
    u=(u16)((u32)g_time*TIME_UNITS/(u32)g_time_max);
    if (g_time>0u && u==0u) u=1u;
    return u;
}

static void try_home(void) {
    u8 b;
    b = bay_of(g_fcol);
    if ((g_open>>b&1u) && !((g_filled>>b)&1u)) {
        g_filled=(u8)(g_filled | (1u<<b));
        add_score((u16)(10u*units_left()));
        if (g_fly_active && g_fly_bay==b) { add_score(200u); g_fly_active=0u; }
        sfx(SFX_HOME);
        draw_homes();
        if (homes_done()) {
            add_score(300u); g_round++; g_state=GS_CLEAR; g_clear_t=90u; sfx(SFX_CLEAR);
        } else { soft_reset(); }
    } else { die(); }
}

static void hop(u8 dir) {
    if (dir==K_LEFT)  { if (g_fcol>0u)        { g_fcol--; sfx(SFX_HOP); } }
    else if (dir==K_RIGHT){ if (g_fcol<(u8)(COLS-1u)) { g_fcol++; sfx(SFX_HOP); } }
    else if (dir==K_DOWN) { if (g_flr<LR_START){ g_flr++; sfx(SFX_HOP); } }
    else if (dir==K_UP) {
        if (g_flr==1u) { try_home(); return; }
        if (g_flr>1u)  { g_flr--; sfx(SFX_HOP); }
    }
    if (g_flr < g_best_lr) { g_best_lr=g_flr; add_score(4u); }
}

/* ---- per-frame update ---- */
static void update_play(void) {
    u8 i, dir, lane;

    /* input: one hop per press */
    if (g_press & K_LEFT)  hop(K_LEFT);
    else if (g_press & K_RIGHT) hop(K_RIGHT);
    else if (g_press & K_UP)    hop(K_UP);
    else if (g_press & K_DOWN)  hop(K_DOWN);
    if (g_state!=GS_PLAY) return;

    /* lane ticks (atomic) */
    for (i=0;i<NLANE;i++) {
        if (LANE_IS_TURT(i)) dive_clk[i]++;
        ln_acc[i]++;
        if (ln_acc[i] >= ln_thr[i]) {
            u8 riding;
            ln_acc[i]=0u;
            riding = 0u;
            if (ln_obj[i]!=OBJ_CAR && g_flr==ln_lr[i] && cell_solid(i,g_fcol))
                riding=1u;
            if (ln_dirR[i]) ln_mask[i]=rol8(ln_mask[i]);
            else            ln_mask[i]=ror8(ln_mask[i]);
            ln_dirty[i]=1u;
            if (riding) {
                if (ln_dirR[i]) {
                    if (g_fcol>=(u8)(COLS-1u)) { die(); return; }
                    g_fcol++;
                } else {
                    if (g_fcol==0u) { die(); return; }
                    g_fcol--;
                }
            }
        }
        /* turtle dive redraw: mark dirty a couple times around transitions */
        if (LANE_IS_TURT(i)) {
            u16 t; t=(u16)(dive_clk[i]%DIVE_CYC);
            if (t==0u || t==DIVE_UP || t==(u16)(DIVE_UP+DIVE_BLINK)) ln_dirty[i]=1u;
            if (dive_state(i)==1u) ln_dirty[i]=1u; /* blink animates */
        }
    }

    /* snake */
    if (g_snake_on) {
        if (g_snake_warn>0u) { g_snake_warn--; }
        else {
            g_snake_acc++;
            if (g_snake_acc>=g_snake_thr) {
                g_snake_acc=0u;
                if (g_snake_dirR) {
                    if (g_snake_col>=(u8)(COLS-1u)) { g_snake_col=(u8)(COLS-1u); g_snake_dirR=0u; }
                    else g_snake_col++;
                } else {
                    if (g_snake_col==0u) { g_snake_col=0u; g_snake_dirR=1u; }
                    else g_snake_col--;
                }
                if (g_snake_col==0u || g_snake_col==(u8)(COLS-1u)) sfx(SFX_SIREN);
            }
        }
    }

    /* fly */
    if (!g_fly_active) {
        if (g_fly_timer>0u) g_fly_timer--;
        if (g_fly_timer==0u) {
            u8 cand[NBAY], nc, b;
            nc=0u;
            for (b=0;b<NBAY;b++)
                if ((g_open>>b&1u) && !((g_filled>>b)&1u)) cand[nc++]=b;
            if (nc>0u) { g_fly_active=1u; g_fly_bay=cand[QRandom()%nc]; g_fly_timer=210u; }
            else g_fly_timer=60u;
        }
    } else {
        if (g_fly_timer>0u) g_fly_timer--;
        if (g_fly_timer==0u) { g_fly_active=0u; g_fly_timer=(u16)(180u+(QRandom()%240u)); }
    }

    /* hazard resolution at rest */
    lane = lane_index_for_lr(g_flr);
    if (g_flr>=1u && g_flr<=4u) {                 /* water */
        if (lane!=0xFFu && !cell_solid(lane,g_fcol)) { die(); return; }
    } else if (g_flr>=6u && g_flr<=9u) {          /* road */
        if (lane!=0xFFu && ((ln_mask[lane]>>g_fcol)&1u)) { die(); return; }
    } else if (g_flr==LR_SIDEWALK) {              /* snake */
        if (g_snake_on && g_snake_warn==0u && g_snake_col==g_fcol) { die(); return; }
    }

    /* timer */
    if (g_time>0u) g_time--;
    if (g_time==0u) { die(); return; }

    /* redraw dirty lanes */
    for (i=0;i<NLANE;i++) if (ln_dirty[i]) { draw_lane(i); ln_dirty[i]=0u; }
    /* timebar on unit change */
    { u16 u; u=units_left(); if ((u8)u != g_units_prev) { g_units_prev=(u8)u; draw_timebar(); } }
    draw_score();
    draw_snake();
    draw_fly();
    draw_frog();
    (void)dir;
}

/* ---- screens ---- */
static void draw_title(void) {
    u8 j;
    FillScreen(SCR_2_PLANE, T_BLANK, PAL_AQUA);
    FillScreen(SCR_1_PLANE, ' ', HP_AQUA);
    for (j=0;j<24u;j++) UnsetSprite(j);
    PrintString(SCR_1_PLANE, HP_GREEN, 6, 3, "FROGGER");
    PrintString(SCR_1_PLANE, HP_AQUA,  1, 5, "VFD TABLETOP STYLE");
    PrintString(SCR_1_PLANE, HP_AQUA,  2, 8, "A: SKILL 1  4 HOMES");
    PrintString(SCR_1_PLANE, HP_RED,   2,10, "B: SKILL 2  6 HOMES");
    PrintString(SCR_1_PLANE, HP_AQUA,  0,13, "L/R/U/D HOP");
    PrintString(SCR_1_PLANE, HP_AQUA,  1,16, "STUDIO SO NOT KANSAI");
    /* one static frog on the title */
    SetSprite(SP_FROG+0, T_FROG_TL, 0, 72u, 24u, SP_FROG);
    SetSprite(SP_FROG+1, T_FROG_TR, 0, 80u, 24u, SP_FROG);
    SetSprite(SP_FROG+2, T_FROG_BL, 0, 72u, 32u, SP_FROG);
    SetSprite(SP_FROG+3, T_FROG_BR, 0, 80u, 32u, SP_FROG);
}

static void draw_over(void) {
    char b[6];
    u8 j;
    FillScreen(SCR_2_PLANE, T_BLANK, PAL_AQUA);
    FillScreen(SCR_1_PLANE, ' ', HP_AQUA);
    for (j=0;j<24u;j++) UnsetSprite(j);
    PrintString(SCR_1_PLANE, HP_RED, 5, 4, "GAME OVER");
    PrintString(SCR_1_PLANE, HP_AQUA,3, 7, "SCORE");
    b[0]=(u8)('0'+(g_score/10000u)%10u);
    b[1]=(u8)('0'+(g_score/1000u)%10u);
    b[2]=(u8)('0'+(g_score/100u)%10u);
    b[3]=(u8)('0'+(g_score/10u)%10u);
    b[4]=(u8)('0'+g_score%10u); b[5]=0;
    PrintString(SCR_1_PLANE, HP_AQUA, 9, 7, b);
    PrintString(SCR_1_PLANE, HP_AQUA,3, 9, "BEST");
    b[0]=(u8)('0'+(g_best/10000u)%10u);
    b[1]=(u8)('0'+(g_best/1000u)%10u);
    b[2]=(u8)('0'+(g_best/100u)%10u);
    b[3]=(u8)('0'+(g_best/10u)%10u);
    b[4]=(u8)('0'+g_best%10u); b[5]=0;
    PrintString(SCR_1_PLANE, HP_AQUA, 9, 9, b);
    PrintString(SCR_1_PLANE, HP_AQUA,2,13, "A OR B TO PLAY");
}

static void draw_clear(void) {
    char b[3];
    FillScreen(SCR_1_PLANE, ' ', HP_AQUA);
    PrintString(SCR_1_PLANE, HP_GREEN, 3, 8, "ROUND");
    b[0]=(u8)('0'+(g_round/10u)%10u);
    b[1]=(u8)('0'+g_round%10u); b[2]=0;
    PrintString(SCR_1_PLANE, HP_GREEN, 9, 8, b);
    PrintString(SCR_1_PLANE, HP_AQUA, 5,10, "GET SET");
}

/* ---- palettes ---- */
static void palettes(void) {
    SetBackgroundColour(RGB(0,0,0));
    SetPalette(SCR_2_PLANE, PAL_AQUA,  RGB(0,0,0), RGB(6,15,15), RGB(3,10,10), RGB(9,15,15));
    SetPalette(SCR_2_PLANE, PAL_BLUE,  RGB(0,0,0), RGB(3,10,15), RGB(2,6,10),  RGB(4,12,15));
    SetPalette(SCR_2_PLANE, PAL_GREEN, RGB(0,0,0), RGB(4,15,4),  RGB(2,10,2),  RGB(6,15,8));
    SetPalette(SCR_2_PLANE, PAL_RED,   RGB(0,0,0), RGB(15,1,1),  RGB(10,0,0),  RGB(15,6,6));
    SetPalette(SCR_2_PLANE, PAL_ADIM,  RGB(0,0,0), RGB(2,6,6),   RGB(1,3,3),   RGB(3,7,7));
    SetPalette(SCR_1_PLANE, HP_AQUA,   RGB(0,0,0), RGB(6,15,15), RGB(9,15,15), RGB(3,10,10));
    SetPalette(SCR_1_PLANE, HP_GREEN,  RGB(0,0,0), RGB(4,15,4),  RGB(6,15,8),  RGB(2,9,2));
    SetPalette(SCR_1_PLANE, HP_RED,    RGB(0,0,0), RGB(15,1,1),  RGB(15,6,6),  RGB(10,0,0));
    SetPalette(SPRITE_PLANE, SP_FROG,  0, RGB(4,15,4), RGB(2,10,2), RGB(6,15,8));
    SetPalette(SPRITE_PLANE, SP_SNAKE, 0, RGB(15,1,1), RGB(10,0,0), RGB(15,6,6));
    SetPalette(SPRITE_PLANE, SP_FLY,   0, RGB(4,15,4), RGB(6,15,8), RGB(2,9,2));
}

/* ---- main ---- */
void main(void) {
    u8 j;
    InitNGPC();
    for (j=0;j<64u;j++) UnsetSprite(j);
    InitialiseQRandom();
    SysSetSystemFont();
    fg_install_tiles();
    palettes();
    g_best=0u;
    g_state=GS_TITLE;
    g_pad_prev=(u8)(JOYPAD&PAD_MASK);
    draw_title();

    while (1) {
        WaitVsync();
        g_pad=(u8)(JOYPAD&PAD_MASK);
        g_press=(u8)(g_pad & (u8)(~g_pad_prev));
        g_pad_prev=g_pad;

        if (g_state==GS_TITLE) {
            if (g_press & K_A) start_game(1u);
            else if (g_press & K_B) start_game(2u);
        } else if (g_state==GS_PLAY) {
            update_play();
        } else if (g_state==GS_CLEAR) {
            if (g_clear_t==90u) draw_clear();
            if (g_clear_t>0u) g_clear_t--;
            if (g_clear_t==0u) { new_round(); draw_board_full(); g_state=GS_PLAY; }
        } else if (g_state==GS_OVER) {
            if (g_press & (K_A|K_B)) { draw_title(); g_state=GS_TITLE; }
        }
    }
}
