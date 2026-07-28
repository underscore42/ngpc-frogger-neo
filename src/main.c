/*
 * FROGGER NEO - NGPC Homebrew
 * underscore42
 *
 * Sprites from frogger.bmp (Konami (c) - fan project, not commercial)
 *
 * TILE RAM:
 *   0xA000 = single tile RAM (font+sprites+BG) (font 0-143, our BG tiles 144+)  
 *   
 *   SysSetSystemFont called ONCE in main(), never again.
 *
 * VERTICAL ARCADE LAYOUT (rev 2):
 *   Playfield = cols 3-16 (112px) centred; cols 0-2 / 17-19 are black
 *   bezel sidebars like the arcade cabinet. Score strip row 0, lives +
 *   timer strip row 18, double-height start bank rows 16-17.
 *
 * OBJECT WRAP - px stored as u16 with 256 bias, in PLAYFIELD space:
 *   Playfield pixel X = px - 256 (0..111); screen x = that + 24 (PF_PX0)
 *   This avoids all signed arithmetic - pure u16 comparisons throughout.
 *   RIGHT wrap: if px >= 256+112 -> px = 256 - obj_width
 *   LEFT  wrap: if px < 256 - obj_width -> px = 256+112
 *   Draw only when the 8px column is fully inside the playfield window
 */

#define CARTHDR_IMPL
#include "carthdr.h"
#include "ngpc.h"
#include "library.h"

/* ===== INPUT ===== */
#define J_UP     0x01
#define J_DOWN   0x02
#define J_LEFT   0x04
#define J_RIGHT  0x08
#define J_A      0x10
#define J_B      0x20

/* ===== LAYOUT ===== */
#define TCOLS 20
#define TROWS 19
#define TW    8
#define TH    8
#define SCR_W 160

/* Vertical arcade layout: playfield cols 3-16 (112px) centred, black
   bezel sidebars cols 0-2 / 17-19, score strip row 0, lives+timer row 18.
   All object X logic runs in PLAYFIELD space (0..PF_W); PF_PX0 is added
   only at draw time. */
#define PF_X0    3
#define PF_COLS 14
#define PF_PX0  24u          /* PF_X0*TW */
#define PF_W    112u         /* PF_COLS*TW */

#define ROW_HUD_TOP 0
#define ROW_HOME  1
#define ROW_GTOP  2
#define ROW_RIV0  3
#define ROW_RIV1  4
#define ROW_RIV2  5
#define ROW_RIV3  6
#define ROW_RIV4  7
#define ROW_RIV5  8
#define ROW_MED   9
#define ROW_RD0  10
#define ROW_RD1  11
#define ROW_RD2  12
#define ROW_RD3  13
#define ROW_RD4  14
#define ROW_RD5  15
#define ROW_GBOT 16
#define ROW_GBOT2 17
#define ROW_HUD_BOT 18

#define FROG_TX  9
#define FROG_TY 16

/* px bias: on-screen x = px_biased - PX_BIAS */
#define PX_BIAS 256u

/* Sprite tile IDs - all in single tile RAM, IDs 148-255 */
#define SPR_BASE 148
#define T_FU0_TL 148
#define T_FU0_TR 149
#define T_FU0_BL 150
#define T_FU0_BR 151
#define T_FU1_TL 152
#define T_FU1_TR 153
#define T_FU1_BL 154
#define T_FU1_BR 155
#define T_FR0_TL 156
#define T_FR0_TR 157
#define T_FR0_BL 158
#define T_FR0_BR 159
#define T_FR1_TL 160
#define T_FR1_TR 161
#define T_FR1_BL 162
#define T_FR1_BR 163
#define T_FD_TL 164
#define T_FD_TR 165
#define T_FD_BL 166
#define T_FD_BR 167
#define T_FL_TL 168
#define T_FL_TR 169
#define T_FL_BL 170
#define T_FL_BR 171
#define T_HOCC_TL 172
#define T_HOCC_TR 173
#define T_HOCC_BL 174
#define T_HOCC_BR 175
#define T_HEMP_TL 176
#define T_HEMP_TR 177
#define T_HEMP_BL 178
#define T_HEMP_BR 179
#define T_T0_TL 180
#define T_T0_TR 181
#define T_T0_BL 182
#define T_T0_BR 183
#define T_T1_TL 184
#define T_T1_TR 185
#define T_T1_BL 186
#define T_T1_BR 187
#define T_TS_TL 188
#define T_TS_TR 189
#define T_TS_BL 190
#define T_TS_BR 191
#define T_LOG_BASE  192  /* log_0_0: 12 tiles, row0 cols0-5 then row1 cols0-5 */
#define T_LOGS_BASE 196  /* log_0_4: short log merged tiles (IDs 196-197) */
#define T_TRK_BASE  204  /* trk_0_0: 16 tiles, row0 cols0-7 then row1 cols0-7 */
#define T_CAR_BASE  220  /* car_0_0:  row0 cols0-1 (IDs 220-221), row1 cols0-1 (224-225) */
#define T_VAN_BASE  222  /* van_0_0:  row0 cols0-1 (IDs 222-223), row1 cols0-1 (226-227) */
/* Turtle draw: T_T0_TL=180, T_T0_TR=181, T_T0_BL=182, T_T0_BR=183 */
/*              T_T1_TL=184, T_T1_TR=185, T_T1_BL=186, T_T1_BR=187 */
/* Submerged:   T_TS_TL=188, T_TS_TR=189, T_TS_BL=190, T_TS_BR=191 */
#define T_LOG_0_1 193
#define T_LOG_0_2 194
#define T_LOG_0_3 195
#define T_LOG_0_4 196
#define T_LOG_0_5 197
#define T_LOG_1_0 198
#define T_LOG_1_1 199
#define T_LOG_1_2 200
#define T_LOG_1_3 201
#define T_LOG_1_4 202
#define T_LOG_1_5 203
#define T_TRK_0_0 204
#define T_TRK_0_1 205
#define T_TRK_0_2 206
#define T_TRK_0_3 207
#define T_TRK_0_4 208
#define T_TRK_0_5 209
#define T_TRK_0_6 210
#define T_TRK_0_7 211
#define T_TRK_1_0 212
#define T_TRK_1_1 213
#define T_TRK_1_2 214
#define T_TRK_1_3 215
#define T_TRK_1_4 216
#define T_TRK_1_5 217
#define T_TRK_1_6 218
#define T_TRK_1_7 219
#define T_CAR_0_0 220
#define T_CAR_0_1 221
#define T_CAR_0_2 222
#define T_CAR_0_3 223
#define T_CAR_1_0 224
#define T_CAR_1_1 225
#define T_CAR_1_2 226
#define T_CAR_1_3 227
#define T_SK_TL 228
#define T_SK_TR 229
#define T_SK_BL 230
#define T_SK_BR 231
#define T_DTH_TL 232
#define T_DTH_TR 233
#define T_DTH_BL 234
#define T_DTH_BR 235
#define T_FLY_TL 236
#define T_FLY_TR 237
#define T_FLY_BL 238
#define T_FLY_BR 239
#define T_SNK_0_0 240
#define T_SNK_0_1 241
#define T_SNK_0_2 242
#define T_SNK_0_3 243
#define T_SNK_0_4 244
#define T_SNK_0_5 245
#define T_SNK_0_6 246
#define T_SNK_0_7 247
#define T_SNK_1_0 248
#define T_SNK_1_1 249
#define T_SNK_1_2 250
#define T_SNK_1_3 251
#define T_SNK_1_4 252
#define T_SNK_1_5 253
#define T_SNK_1_6 254
#define T_SNK_1_7 255

/* ===== SCROLL TILE IDs (0xA000 via InstallTileSetAt, IDs 144+) ===== */
#define T_GRASS   144
#define T_WATER   145
#define T_ROAD    146
#define T_MEDIAN  147

/* ===== PALETTES ===== */
#define P_FROG  0   /* sprite: trans/lt-grn/dk-grn/red */
#define P_LOG   1   /* sprite: trans/brn/lt-brn/dk-brn */
#define P_TURT  2   /* sprite: trans/red/grn/salmon */
#define P_VEH   3   /* sprite: trans/white/blue/red - car */
#define P_SKULL 3   /* skull/death reuse P_VEH slot - white skull */
#define P_VAN   1   /* truck reuses P_LOG slot - brown truck */
#define P_GRASS 0   /* scroll SCR_2: blk/dk-grn/md-grn/lt-grn */
#define P_WATER 1   /* scroll SCR_2: dk-blu/md-blu/lt-blu/wht */
#define P_ROAD  2   /* scroll SCR_2: dk-gry/md-gry/lt-gry/ylw */
#define P_HUD   3   /* scroll SCR_1 */

/* ===== SPRITE SLOTS ===== */
/* Frog: 4 slots (2 cols x 2 rows) */
#define SL_FROG   0   /* slots 0-3 */
#define SL_OBJ    4   /* lane objects start here; frog=0-3 */
#define SL_MAX   56  /* obj slots 4-55; lives=56-58, fly=60-63 */
#define SL_FLY0  60   /* fly: 4 slots (clear of obj and life slots) */
#define SL_FLY1  61
#define SL_FLY2  62
#define SL_FLY3  63

/* ===== OBJECT TYPES ===== */
#define OBJ_LOG_S  1  /* short log: 2 cols */
#define OBJ_LOG_L  2  /* long log:  6 cols */
#define OBJ_TURT   3  /* turtle:    2 cols */
#define OBJ_CAR    4  /* car:       4 cols */
#define OBJ_TRUCK  5  /* truck:     2 cols */
#define OBJ_VAN    6  /* van/bus:   2 cols */

/* ===== STATES / DIRECTION ===== */
#define DIR_UP 0
#define DIR_DN 1
#define DIR_LT 2
#define DIR_RT 3
#define GS_TITLE    0
#define GS_PLAY     1
#define GS_DYING    2
#define GS_GAMEOVER 3
#define GS_WIN      4
#define GS_LEVELUP  5

#define MAX_LIVES  3
#define NUM_HOMES  5
#define MAX_OBJS  26
#define TIMER_MAX 1800

/* ===== TILE DATA ===== */

/* Sprites from frogger.bmp - black=transparent, 2bpp packed */

/* FROG UP f0 (2x2) */
static const unsigned short t_fu0_tl[8] = {0x0000,0x0005,0x0839,0x2869,0x0859,0x0A55,0x0065,0x0A55};
static const unsigned short t_fu0_tr[8] = {0x0000,0x4000,0xB080,0xA4A0,0x6480,0x5680,0x9400,0x6680};
static const unsigned short t_fu0_bl[8] = {0x0855,0x2815,0x0800,0x0000,0x0000,0x0000,0x0000,0x0000};
static const unsigned short t_fu0_br[8] = {0x6480,0x50A0,0x0080,0x0000,0x0000,0x0000,0x0000,0x0000};

/* FROG UP f1 (2x2) */
static const unsigned short t_fu1_tl[8] = {0x0000,0x0205,0x0A39,0x0869,0x0859,0x0255,0x0065,0x0095};
static const unsigned short t_fu1_tr[8] = {0x0000,0x4200,0xB280,0xA480,0x6480,0x5600,0x9400,0x6400};
static const unsigned short t_fu1_bl[8] = {0x0255,0x0295,0x0805,0x2000,0x0A00,0x0080,0x0000,0x0000};
static const unsigned short t_fu1_br[8] = {0x6600,0x5A00,0x4080,0x0020,0x0280,0x0800,0x0000,0x0000};

/* FROG RIGHT f0 (2x2) */
static const unsigned short t_fr0_tl[8] = {0x0000,0x010A,0x0536,0x0196,0x01A6,0x01AA,0x009A,0x006A};
static const unsigned short t_fr0_tr[8] = {0x0000,0x8100,0x7140,0x5900,0x9900,0xA800,0x6800,0x9800};
static const unsigned short t_fr0_bl[8] = {0x016A,0x015A,0x010A,0x0100,0x0100,0x0500,0x0100,0x0000};
static const unsigned short t_fr0_br[8] = {0x9500,0x9500,0x8100,0x0100,0x0100,0x0140,0x0100,0x0000};

/* FROG RIGHT f1 (2x2) */
static const unsigned short t_fr1_tl[8] = {0x0000,0x0205,0x0A39,0x0869,0x0859,0x0255,0x0065,0x0095};
static const unsigned short t_fr1_tr[8] = {0x0000,0x4200,0xB280,0xA480,0x6480,0x5600,0x9400,0x6400};
static const unsigned short t_fr1_bl[8] = {0x0255,0x0295,0x0805,0x2000,0x0A00,0x0080,0x0000,0x0000};
static const unsigned short t_fr1_br[8] = {0x6600,0x5A00,0x4080,0x0020,0x0280,0x0800,0x0000,0x0000};

/* FROG DOWN f0 (2x2) */
static const unsigned short t_fd_tl[8] = {0x0000,0x0000,0x0000,0x0000,0x0000,0x0800,0x2815,0x0855};
static const unsigned short t_fd_tr[8] = {0x0000,0x0000,0x0000,0x0000,0x0000,0x0080,0x50A0,0x6480};
static const unsigned short t_fd_bl[8] = {0x0A55,0x0065,0x0A55,0x0859,0x2869,0x0839,0x0005,0x0000};
static const unsigned short t_fd_br[8] = {0x6680,0x9400,0x5680,0x6480,0xA4A0,0xB080,0x4000,0x0000};

/* FROG LEFT f0 (2x2) */
static const unsigned short t_fl_tl[8] = {0x0000,0x0042,0x014D,0x0065,0x0066,0x002A,0x0029,0x0026};
static const unsigned short t_fl_tr[8] = {0x0000,0xA040,0x9C50,0x9640,0x9A40,0xAA40,0xA600,0xA900};
static const unsigned short t_fl_bl[8] = {0x0056,0x0056,0x0042,0x0040,0x0040,0x0140,0x0040,0x0000};
static const unsigned short t_fl_br[8] = {0xA940,0xA540,0xA040,0x0040,0x0040,0x0050,0x0040,0x0000};

/* HOME OCCUPIED (2x2) */
static const unsigned short t_hocc_tl[8] = {0x0000,0x0000,0x0000,0x00A8,0x00B8,0x0155,0x05FF,0x0155};
static const unsigned short t_hocc_tr[8] = {0x0000,0x0000,0x0000,0x2A00,0x2E00,0x5540,0xFF50,0x5540};
static const unsigned short t_hocc_bl[8] = {0x0095,0x006A,0x0155,0x0156,0x015A,0x009A,0x0196,0x0000};
static const unsigned short t_hocc_br[8] = {0x5600,0xA900,0x5540,0x9540,0xA540,0xA600,0x9640,0x0000};

/* HOME EMPTY (2x2) */
static const unsigned short t_hemp_tl[8] = {0x0000,0x0000,0x0000,0x000A,0x0000,0x0080,0x0205,0x0015};
static const unsigned short t_hemp_tr[8] = {0x0000,0x0000,0x0000,0x0800,0x0000,0x0080,0x5420,0x5500};
static const unsigned short t_hemp_bl[8] = {0x0015,0x0205,0x0080,0x0000,0x0008,0x0000,0x0000,0x0000};
static const unsigned short t_hemp_br[8] = {0x5500,0x5420,0x0080,0x0000,0x2800,0x0000,0x0000,0x0000};

/* TURTLE f0 (2x2) */
static const unsigned short t_t0_tl[8] = {0x0000,0x0000,0x0080,0x0295,0x0055,0x0155,0x0955,0x2955};
static const unsigned short t_t0_tr[8] = {0x0000,0x0000,0x0020,0x55A8,0x5560,0x5550,0x5550,0x55D8};
static const unsigned short t_t0_bl[8] = {0x0975,0x017F,0x005F,0x0295,0x0080,0x0000,0x0000,0x0000};
static const unsigned short t_t0_br[8] = {0x57D0,0xFF50,0xFD60,0x55A8,0x0020,0x0000,0x0000,0x0000};

/* TURTLE f1 (2x2) */
static const unsigned short t_t1_tl[8] = {0x0000,0x0200,0x0A80,0x0295,0x0055,0x0155,0x3955,0xA955};
static const unsigned short t_t1_tr[8] = {0x0020,0x00A0,0x0280,0x55A0,0x5560,0x5550,0x5552,0x55D8};
static const unsigned short t_t1_bl[8] = {0x3975,0x017F,0x005F,0x0295,0x0A80,0x0200,0x0000,0x0000};
static const unsigned short t_t1_br[8] = {0x57D0,0xFF50,0xFD60,0x55A0,0x0280,0x00A0,0x0020,0x0000};

/* TURTLE SUBMERGED (2x2) */
static const unsigned short t_ts_tl[8] = {0x0000,0x0020,0x00A0,0x0095,0x0055,0x0155,0x0155,0x3955};
static const unsigned short t_ts_tr[8] = {0x0080,0x0008,0x0228,0x55A0,0x5560,0x5550,0x5550,0x55DA};
static const unsigned short t_ts_bl[8] = {0xA975,0x397F,0x005F,0x0095,0x00A0,0x0020,0x0000,0x0000};
static const unsigned short t_ts_br[8] = {0x57D0,0xFF50,0xFD60,0x55A0,0x0228,0x0008,0x0080,0x0000};

/* LOG (6x2=12 tiles) */
static const unsigned short t_log_0_0[8] = {0x0000,0x0000,0x0000,0x0000,0x0000,0x0AA8,0x1565,0x5556};
static const unsigned short t_log_0_1[8] = {0x0000,0x0000,0x0000,0x0000,0x0000,0xA8AA,0x5595,0x5555};
static const unsigned short t_log_0_2[8] = {0x0000,0x0000,0x0000,0x0000,0x0000,0xA2AA,0x5565,0x6555};
static const unsigned short t_log_0_3[8] = {0x0000,0x0000,0x0000,0x0000,0x0000,0xA2A2,0x5655,0x5555};
static const unsigned short t_log_0_4[8] = {0x0000,0x0000,0x0000,0x0000,0x0000,0xAA8A,0x5559,0x6555};
static const unsigned short t_log_0_5[8] = {0x0000,0x0000,0x0000,0x0000,0x0000,0xA280,0x6694,0x5969};
static const unsigned short t_log_1_0[8] = {0x5555,0x5669,0x5555,0x5555,0x1555,0x0F3F,0x0000,0x0000};
static const unsigned short t_log_1_1[8] = {0x5A55,0x555A,0x5955,0x5555,0x5555,0xDF3F,0x0000,0x0000};
static const unsigned short t_log_1_2[8] = {0x5569,0x5955,0x5965,0x5555,0x5555,0xFCDF,0x0000,0x0000};
static const unsigned short t_log_1_3[8] = {0x6965,0x595A,0x5555,0x5555,0x5555,0xF3DF,0x0000,0x0000};
static const unsigned short t_log_1_4[8] = {0x556A,0x6555,0x5595,0x5555,0x5555,0xF0F7,0x0000,0x0000};
static const unsigned short t_log_1_5[8] = {0x6699,0x6659,0x659B,0x596F,0x56BC,0xFCF0,0x0000,0x0000};

/* TRUCK (8x2=16 tiles) */
static const unsigned short t_trk_0_0[8] = {0x0000,0x0000,0x1550,0x2AA0,0x2AA8,0xAAAA,0x2AAA,0x2AAA};
static const unsigned short t_trk_0_1[8] = {0x0000,0x0000,0x0000,0x0150,0x0AA8,0xAB68,0xAADA,0xAAFA};
static const unsigned short t_trk_0_2[8] = {0x0000,0x0000,0x0000,0x0540,0x3FF0,0xFFFF,0x3DFF,0x37FF};
static const unsigned short t_trk_0_3[8] = {0x0000,0x0000,0x0000,0x0540,0xFFFC,0xFFFF,0xF7F7,0xFDFF};
static const unsigned short t_trk_0_4[8] = {0x0000,0x0000,0x2A2A,0xFFFF,0x5555,0x5555,0x5555,0x5555};
static const unsigned short t_trk_0_5[8] = {0x0000,0x0000,0x0000,0xFFFF,0x5555,0x5555,0x5555,0x5555};
static const unsigned short t_trk_0_6[8] = {0x0000,0x0000,0x2A00,0xFFC2,0x5545,0x5545,0x5575,0x5575};
static const unsigned short t_trk_0_7[8] = {0x0000,0x0000,0x0000,0xA0E8,0x5F57,0x5D55,0x5757,0x5F57};
static const unsigned short t_trk_1_0[8] = {0x2AAA,0x2AAA,0xAAAA,0x2AA8,0x2AA0,0x1550,0x0000,0x0000};
static const unsigned short t_trk_1_1[8] = {0xAAFA,0xAAFA,0xABE8,0x0AA8,0x0150,0x0000,0x0000,0x0000};
static const unsigned short t_trk_1_2[8] = {0x3FFF,0x3FFF,0xFFFF,0x3FF0,0x0540,0x0000,0x0000,0x0000};
static const unsigned short t_trk_1_3[8] = {0xFFFF,0xFFF7,0xFFFF,0xFFFC,0x0540,0x0000,0x0000,0x0000};
static const unsigned short t_trk_1_4[8] = {0x5555,0x5555,0x5555,0x5555,0x5555,0xFFFF,0x2A2A,0x0000};
static const unsigned short t_trk_1_5[8] = {0x5555,0x5555,0x5555,0x5555,0x5555,0xFFFF,0x0000,0x0000};
static const unsigned short t_trk_1_6[8] = {0x5575,0x5575,0x5575,0x5545,0x5545,0xFFC2,0x2A00,0x0000};
static const unsigned short t_trk_1_7[8] = {0x5F57,0x5F57,0x5F57,0x5F55,0x5F57,0xA068,0x0000,0x0000};

/* CAR (4x2=8 tiles) */
static const unsigned short t_car_0_0[8] = {0x00F0,0x00F0,0x03C0,0x0000,0x0150,0x0000,0x0000,0x0000};
static const unsigned short t_car_0_1[8] = {0x1F55,0x1F55,0x555D,0x1550,0x0540,0x0000,0x0000,0x0000};
static const unsigned short t_car_0_2[8] = {0x5F55,0x5F55,0x7D55,0x5554,0x0540,0x0000,0x0000,0x0000};
static const unsigned short t_car_0_3[8] = {0xAAAA,0xAAAA,0xAAAA,0xAAAA,0xAAAA,0x5555,0x0000,0x0000};
static const unsigned short t_car_1_0[8] = {0x6696,0x5595,0x5555,0x5555,0x5555,0x5555,0x5555,0x5555};
static const unsigned short t_car_1_1[8] = {0x0000,0x0000,0x0000,0x0000,0x0003,0x0053,0x0043,0x0005};
static const unsigned short t_car_1_2[8] = {0x0000,0x03C0,0x0FF0,0xFF00,0xFD40,0xF550,0xD554,0x5555};
static const unsigned short t_car_1_3[8] = {0x0000,0x0000,0x0AA0,0x2AAA,0x6BBF,0x6BEA,0x57D5,0x6BEA};

/* SKULL (2x2) */
static const unsigned short t_sk_tl[8] = {0x0015,0x0055,0x0145,0x0105,0x5155,0x5015,0x0100,0x0405};
static const unsigned short t_sk_tr[8] = {0x5000,0x5400,0x4500,0x4100,0x5514,0x5014,0x0100,0x4040};
static const unsigned short t_sk_bl[8] = {0x0040,0x0010,0x0004,0x0001,0x0004,0x0010,0x0140,0x0140};
static const unsigned short t_sk_br[8] = {0x0400,0x1000,0x4000,0x0000,0x4000,0x1000,0x0500,0x0500};

/* DEATH EXPLOSION (2x2) */
static const unsigned short t_dth_tl[8] = {0x0015,0x0055,0x0055,0x0015,0x0500,0x0400,0x0000,0x0000};
static const unsigned short t_dth_tr[8] = {0x5400,0x5400,0x4500,0x0500,0x0140,0x0040,0x0000,0x0000};
static const unsigned short t_dth_bl[8] = {0x0000,0x0000,0x0400,0x0511,0x0155,0x0554,0x0554,0x0154};
static const unsigned short t_dth_br[8] = {0x0000,0x0000,0x4000,0x4000,0x0000,0x0000,0x0000,0x0000};

/* FLY (2x2) */
static const unsigned short t_fly_tl[8] = {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000};
static const unsigned short t_fly_tr[8] = {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x4000,0x0000};
static const unsigned short t_fly_bl[8] = {0x0004,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000};
static const unsigned short t_fly_br[8] = {0x0400,0x4000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000};

/* SNAKE (8x2=16 tiles) */
static const unsigned short t_snk_0_0[8] = {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0005,0x0055};
static const unsigned short t_snk_0_1[8] = {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x4000,0x5540};
static const unsigned short t_snk_0_2[8] = {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0055};
static const unsigned short t_snk_0_3[8] = {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x5400};
static const unsigned short t_snk_0_4[8] = {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000};
static const unsigned short t_snk_0_5[8] = {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000};
static const unsigned short t_snk_0_6[8] = {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000};
static const unsigned short t_snk_0_7[8] = {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0150,0x0594};
static const unsigned short t_snk_1_0[8] = {0x0100,0x0400,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000};
static const unsigned short t_snk_1_1[8] = {0x1555,0x0015,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000};
static const unsigned short t_snk_1_2[8] = {0x0555,0x5000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000};
static const unsigned short t_snk_1_3[8] = {0x5555,0x0155,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000};
static const unsigned short t_snk_1_4[8] = {0x0000,0x0000,0x1001,0x0405,0x0154,0x0000,0x0000,0x0000};
static const unsigned short t_snk_1_5[8] = {0x0000,0x1554,0x5554,0x5000,0x0000,0x0000,0x0000,0x0000};
static const unsigned short t_snk_1_6[8] = {0x5500,0x5550,0x0055,0x0005,0x0000,0x0000,0x0000,0x0000};
static const unsigned short t_snk_1_7[8] = {0x0554,0x1540,0x5500,0x5400,0x0000,0x0000,0x0000,0x0000};

/* BG tile bank (6 tiles, IDs 144-149 via InstallTileSetAt) */
static const unsigned short bg_bank[4][8] = {
    {0x5555,0x6595,0x5659,0x9565,0x5956,0x6599,0x9655,0x5565}, /* grass  */
    {0xAEAE,0xBAEB,0xEBAE,0xAEBA,0xBAEA,0xEBAE,0xAEAB,0xBABA}, /* water  */
    {0x5555,0x6559,0x5555,0x57D5,0x57D5,0x5555,0x6559,0x5555}, /* road   */
    {0xAAAA,0xBBBB,0xAAAA,0xEEEE,0xAAAA,0xBBBB,0xAAAA,0xEEEE}  /* median */
};

/* FROGGER NEO title bitmap - 20x6 tiles (160x48px) */
/* Palette: black=0, (1, 11, 0)=1, (0, 6, 0)=2, (8, 8, 0)=3 */
static const unsigned short title_tiles[120][8] = {
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* tile 0 (0,0) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* tile 1 (1,0) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* tile 2 (2,0) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* tile 3 (3,0) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* tile 4 (4,0) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* tile 5 (5,0) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* tile 6 (6,0) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* tile 7 (7,0) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* tile 8 (8,0) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* tile 9 (9,0) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* tile 10 (10,0) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* tile 11 (11,0) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* tile 12 (12,0) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* tile 13 (13,0) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* tile 14 (14,0) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* tile 15 (15,0) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* tile 16 (16,0) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* tile 17 (17,0) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* tile 18 (18,0) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* tile 19 (19,0) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* tile 20 (0,1) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* tile 21 (1,1) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x00AA}, /* tile 22 (2,1) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0xAAAA}, /* tile 23 (3,1) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0xA00A}, /* tile 24 (4,1) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0xAAAA}, /* tile 25 (5,1) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0xA000}, /* tile 26 (6,1) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0AAA}, /* tile 27 (7,1) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0xAA00}, /* tile 28 (8,1) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x000A}, /* tile 29 (9,1) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0xAAAA}, /* tile 30 (10,1) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* tile 31 (11,1) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0xAAAA}, /* tile 32 (12,1) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0xA000}, /* tile 33 (13,1) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0xAAAA}, /* tile 34 (14,1) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0xAA00}, /* tile 35 (15,1) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0xAAAA}, /* tile 36 (16,1) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0xAA00}, /* tile 37 (17,1) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* tile 38 (18,1) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* tile 39 (19,1) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* tile 40 (0,2) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* tile 41 (1,2) */
    {0x0055,0x0355,0x0356,0x0356,0x0356,0x0355,0x0355,0x0355}, /* tile 42 (2,2) */
    {0x5555,0xFFFF,0x0000,0x0000,0x0000,0xAAAA,0x5556,0xFFF8}, /* tile 43 (3,2) */
    {0x6005,0xC035,0x0035,0x0035,0x0035,0x0035,0x0035,0x0035}, /* tile 44 (4,2) */
    {0x5555,0x5FFF,0x5003,0x5003,0x5003,0x5005,0x5035,0x5555}, /* tile 45 (5,2) */
    {0x5A00,0x5600,0x5600,0x5603,0x5603,0x5603,0x5603,0xFC03}, /* tile 46 (6,2) */
    {0x0555,0x95FF,0x5500,0x5500,0x5500,0x5500,0x5500,0x5500}, /* tile 47 (7,2) */
    {0x5600,0xF5A0,0x3560,0x3560,0x3560,0x3560,0x3560,0x3560}, /* tile 48 (8,2) */
    {0x0005,0x0095,0x0056,0x095C,0x0560,0x3560,0x3560,0x3560}, /* tile 49 (9,2) */
    {0x5556,0xFFFC,0x0000,0x0000,0x0000,0x0AAA,0x0556,0x3F56}, /* tile 50 (10,2) */
    {0x0000,0x0009,0x0005,0x0095,0x0056,0x0356,0x0356,0x0356}, /* tile 51 (11,2) */
    {0x5555,0x5FFF,0x6000,0xC000,0x0000,0x00AA,0x0055,0x03F5}, /* tile 52 (12,2) */
    {0x6000,0xC003,0x0003,0x0003,0x0003,0xA003,0x6003,0x6003}, /* tile 53 (13,2) */
    {0x5555,0x55FF,0x5600,0x5600,0x5600,0x55AA,0x5555,0x55FF}, /* tile 54 (14,2) */
    {0x5600,0xFC03,0x0003,0x0003,0x0003,0xA003,0x6003,0xC003}, /* tile 55 (15,2) */
    {0x5555,0x55FF,0x5500,0x5500,0x5500,0x5500,0x5503,0x5555}, /* tile 56 (16,2) */
    {0x55A0,0xF560,0x3560,0x3560,0x3560,0x5560,0x5560,0x5FC0}, /* tile 57 (17,2) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* tile 58 (18,2) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* tile 59 (19,2) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* tile 60 (0,3) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0015,0x0006,0x00FD}, /* tile 61 (1,3) */
    {0x0356,0x0356,0x0356,0x0356,0x0356,0x03FC,0x0000,0x0000}, /* tile 62 (2,3) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* tile 63 (3,3) */
    {0x0035,0x0035,0x0035,0x0035,0x0035,0x003F,0x0000,0x0000}, /* tile 64 (4,3) */
    {0x5556,0x5555,0x5555,0x5FF5,0x6035,0xC03F,0x0000,0x0000}, /* tile 65 (5,3) */
    {0x0003,0xA003,0x6003,0x5A03,0x5600,0xFC00,0x0000,0x0000}, /* tile 66 (6,3) */
    {0x5500,0x5500,0x5500,0xF555,0x3555,0x3FFF,0x0000,0x0000}, /* tile 67 (7,3) */
    {0x3560,0x3560,0x3560,0x55C0,0x5600,0xFC00,0x0000,0x0000}, /* tile 68 (8,3) */
    {0x3560,0x3F5A,0x0356,0x03F5,0x0035,0x003F,0x0000,0x0000}, /* tile 69 (9,3) */
    {0x0356,0x0356,0x0356,0xA956,0x5556,0xFFFC,0x0000,0x0000}, /* tile 70 (10,3) */
    {0x0356,0x03F5,0x0035,0x003F,0x0003,0x0003,0x0000,0x0000}, /* tile 71 (11,3) */
    {0x0035,0xA035,0x6035,0x5A95,0x5555,0xFFFF,0x0000,0x0000}, /* tile 72 (12,3) */
    {0x6003,0x6003,0x6003,0x6003,0x6003,0xC003,0x0000,0x0000}, /* tile 73 (13,3) */
    {0x5600,0x5600,0x5600,0x55AA,0x5555,0xFFFF,0x0000,0x0000}, /* tile 74 (14,3) */
    {0x0003,0x0003,0x0003,0xAA03,0x5603,0xFC03,0x0000,0x0000}, /* tile 75 (15,3) */
    {0x5555,0x5555,0x5555,0x55FF,0x5603,0xFC03,0x0000,0x0000}, /* tile 76 (16,3) */
    {0x6000,0x5A00,0x5600,0x55A0,0x5560,0xFFC0,0x0000,0x0000}, /* tile 77 (17,3) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0003,0x003F}, /* tile 78 (18,3) */
    {0x0000,0x0000,0x0000,0x0000,0x2200,0xFE00,0xFF00,0x3F80}, /* tile 79 (19,3) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* tile 80 (0,4) */
    {0x0DD7,0x4FFF,0x5DFF,0x55FF,0x07DF,0x00FF,0x001F,0x0014}, /* tile 81 (1,4) */
    {0x4000,0xC000,0xF000,0xD540,0xD940,0xF180,0xC180,0x0100}, /* tile 82 (2,4) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* tile 83 (3,4) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* tile 84 (4,4) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* tile 85 (5,4) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* tile 86 (6,4) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* tile 87 (7,4) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* tile 88 (8,4) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* tile 89 (9,4) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* tile 90 (10,4) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* tile 91 (11,4) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* tile 92 (12,4) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* tile 93 (13,4) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* tile 94 (14,4) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* tile 95 (15,4) */
    {0x0000,0x0000,0x0000,0x0000,0x0002,0x002C,0x00BF,0x003F}, /* tile 96 (16,4) */
    {0x0000,0x000B,0x00BF,0x2A3F,0x3F3F,0x3F0F,0xCFCF,0xFFC3}, /* tile 97 (17,4) */
    {0xACFC,0xFE3F,0xC23F,0x2C8F,0xFC8F,0xC080,0xCFE0,0xFF00}, /* tile 98 (18,4) */
    {0x0F80,0x0FC0,0x03C0,0xFFC0,0xFC00,0xC000,0x0000,0x0000}, /* tile 99 (19,4) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* tile 100 (0,5) */
    {0x0015,0x0015,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* tile 101 (1,5) */
    {0x0000,0x5000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* tile 102 (2,5) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* tile 103 (3,5) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* tile 104 (4,5) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* tile 105 (5,5) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* tile 106 (6,5) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* tile 107 (7,5) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* tile 108 (8,5) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* tile 109 (9,5) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* tile 110 (10,5) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* tile 111 (11,5) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* tile 112 (12,5) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* tile 113 (13,5) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* tile 114 (14,5) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* tile 115 (15,5) */
    {0x003F,0x000F,0x000F,0x0003,0x0003,0x0000,0x0000,0x0000}, /* tile 116 (16,5) */
    {0xFFF3,0xFFF0,0xC0C0,0xF000,0xC000,0x0000,0x0000,0x0000}, /* tile 117 (17,5) */
    {0xF000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* tile 118 (18,5) */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000} /* tile 119 (19,5) */
};

#define TITLE_TILES_COUNT 120
#define TITLE_TILE_BASE   256  /* installed at scroll tile ID 256 */
#define TITLE_COLS        20
#define TITLE_ROWS        6

/* ===== GAME STATE ===== */
static u8  g_state;
static u8  g_lives;
static u16 g_score;
static u16 g_hiscore;
static u8  g_homes;      /* bitmask */
static u16 g_timer;
static u8  g_frame;
static u8  g_fx, g_fy, g_fdir, g_fanim;
static u8  g_riding;
static s8  g_ride_dx;
static u8  g_dying_t;
static u8  g_pad_cur, g_pad_prev;
static u8  g_level;      /* 1-10, wraps to 1 at 11 */
static u16 g_dive_timer; /* turtle dive cycle counter */
static u8  g_diving;     /* 1 = turtles currently submerged */
static u8  g_fly_home;   /* which home has the fly (0-4, 0xFF = none) */
static u16 g_fly_timer;  /* countdown to next fly spawn */

/* Object: px_biased = on-screen-x + PX_BIAS, so 0 on screen = 256 stored */
typedef struct { u8 type, row; u16 px; s8 dx; u8 w; } Obj;
static Obj  g_obj[MAX_OBJS];
static u8   g_nobj;
static const u8 g_htx[NUM_HOMES] = {3,6,9,12,15};

/* ===== TILE INSTALL ===== */
/* spr_bank[108][8] */
static const unsigned short spr_bank[108][8] = {
    {0x0000,0x0005,0x0839,0x2869,0x0859,0x0A55,0x0065,0x0A55}, /* 0: fu0_tl ID=148 */
    {0x0000,0x4000,0xB080,0xA4A0,0x6480,0x5680,0x9400,0x6680}, /* 1: fu0_tr ID=149 */
    {0x0855,0x2815,0x0800,0x0000,0x0000,0x0000,0x0000,0x0000}, /* 2: fu0_bl ID=150 */
    {0x6480,0x50A0,0x0080,0x0000,0x0000,0x0000,0x0000,0x0000}, /* 3: fu0_br ID=151 */
    {0x0000,0x0205,0x0A39,0x0869,0x0859,0x0255,0x0065,0x0095}, /* 4: fu1_tl ID=152 */
    {0x0000,0x4200,0xB280,0xA480,0x6480,0x5600,0x9400,0x6400}, /* 5: fu1_tr ID=153 */
    {0x0255,0x0295,0x0805,0x2000,0x0A00,0x0080,0x0000,0x0000}, /* 6: fu1_bl ID=154 */
    {0x6600,0x5A00,0x4080,0x0020,0x0280,0x0800,0x0000,0x0000}, /* 7: fu1_br ID=155 */
    {0x0000,0x010A,0x0536,0x0196,0x01A6,0x01AA,0x009A,0x006A}, /* 8: fr0_tl ID=156 */
    {0x0000,0x8100,0x7140,0x5900,0x9900,0xA800,0x6800,0x9800}, /* 9: fr0_tr ID=157 */
    {0x016A,0x015A,0x010A,0x0100,0x0100,0x0500,0x0100,0x0000}, /* 10: fr0_bl ID=158 */
    {0x9500,0x9500,0x8100,0x0100,0x0100,0x0140,0x0100,0x0000}, /* 11: fr0_br ID=159 */
    {0x0000,0x0205,0x0A39,0x0869,0x0859,0x0255,0x0065,0x0095}, /* 12: fr1_tl ID=160 */
    {0x0000,0x4200,0xB280,0xA480,0x6480,0x5600,0x9400,0x6400}, /* 13: fr1_tr ID=161 */
    {0x0255,0x0295,0x0805,0x2000,0x0A00,0x0080,0x0000,0x0000}, /* 14: fr1_bl ID=162 */
    {0x6600,0x5A00,0x4080,0x0020,0x0280,0x0800,0x0000,0x0000}, /* 15: fr1_br ID=163 */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0800,0x2815,0x0855}, /* 16: fd_tl ID=164 */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0080,0x50A0,0x6480}, /* 17: fd_tr ID=165 */
    {0x0A55,0x0065,0x0A55,0x0859,0x2869,0x0839,0x0005,0x0000}, /* 18: fd_bl ID=166 */
    {0x6680,0x9400,0x5680,0x6480,0xA4A0,0xB080,0x4000,0x0000}, /* 19: fd_br ID=167 */
    {0x0000,0x0042,0x014D,0x0065,0x0066,0x002A,0x0029,0x0026}, /* 20: fl_tl ID=168 */
    {0x0000,0xA040,0x9C50,0x9640,0x9A40,0xAA40,0xA600,0xA900}, /* 21: fl_tr ID=169 */
    {0x0056,0x0056,0x0042,0x0040,0x0040,0x0140,0x0040,0x0000}, /* 22: fl_bl ID=170 */
    {0xA940,0xA540,0xA040,0x0040,0x0040,0x0050,0x0040,0x0000}, /* 23: fl_br ID=171 */
    {0x0000,0x0000,0x0000,0x00A8,0x00B8,0x0155,0x05FF,0x0155}, /* 24: hocc_tl ID=172 */
    {0x0000,0x0000,0x0000,0x2A00,0x2E00,0x5540,0xFF50,0x5540}, /* 25: hocc_tr ID=173 */
    {0x0095,0x006A,0x0155,0x0156,0x015A,0x009A,0x0196,0x0000}, /* 26: hocc_bl ID=174 */
    {0x5600,0xA900,0x5540,0x9540,0xA540,0xA600,0x9640,0x0000}, /* 27: hocc_br ID=175 */
    {0x0000,0x0000,0x0000,0x000A,0x0000,0x0080,0x0205,0x0015}, /* 28: hemp_tl ID=176 */
    {0x0000,0x0000,0x0000,0x0800,0x0000,0x0080,0x5420,0x5500}, /* 29: hemp_tr ID=177 */
    {0x0015,0x0205,0x0080,0x0000,0x0008,0x0000,0x0000,0x0000}, /* 30: hemp_bl ID=178 */
    {0x5500,0x5420,0x0080,0x0000,0x2800,0x0000,0x0000,0x0000}, /* 31: hemp_br ID=179 */
    {0x0000,0x0000,0x0080,0x0295,0x0055,0x0155,0x0955,0x2955}, /* 32: t0_tl ID=180 */
    {0x0000,0x0000,0x0020,0x55A8,0x5560,0x5550,0x5550,0x55D8}, /* 33: t0_tr ID=181 */
    {0x0975,0x017F,0x005F,0x0295,0x0080,0x0000,0x0000,0x0000}, /* 34: t0_bl ID=182 */
    {0x57D0,0xFF50,0xFD60,0x55A8,0x0020,0x0000,0x0000,0x0000}, /* 35: t0_br ID=183 */
    {0x0000,0x0200,0x0A80,0x0295,0x0055,0x0155,0x3955,0xA955}, /* 36: t1_tl ID=184 */
    {0x0020,0x00A0,0x0280,0x55A0,0x5560,0x5550,0x5552,0x55D8}, /* 37: t1_tr ID=185 */
    {0x3975,0x017F,0x005F,0x0295,0x0A80,0x0200,0x0000,0x0000}, /* 38: t1_bl ID=186 */
    {0x57D0,0xFF50,0xFD60,0x55A0,0x0280,0x00A0,0x0020,0x0000}, /* 39: t1_br ID=187 */
    {0x0000,0x0020,0x00A0,0x0095,0x0055,0x0155,0x0155,0x3955}, /* 40: ts_tl ID=188 */
    {0x0080,0x0008,0x0228,0x55A0,0x5560,0x5550,0x5550,0x55DA}, /* 41: ts_tr ID=189 */
    {0xA975,0x397F,0x005F,0x0095,0x00A0,0x0020,0x0000,0x0000}, /* 42: ts_bl ID=190 */
    {0x57D0,0xFF50,0xFD60,0x55A0,0x0228,0x0008,0x0080,0x0000}, /* 43: ts_br ID=191 */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0AA8,0x1565,0x5556}, /* 44: log_0_0 ID=192 */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0xA8AA,0x5595,0x5555}, /* 45: log_0_1 ID=193 */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0xA2AA,0x5565,0x6555}, /* 46: log_0_2 ID=194 */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0xA2A2,0x5655,0x5555}, /* 47: log_0_3 ID=195 */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0xAA8A,0x5559,0x6555}, /* 48: log_0_4 ID=196 */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0xA280,0x6694,0x5969}, /* 49: log_0_5 ID=197 */
    {0x5555,0x5669,0x5555,0x5555,0x1555,0x0F3F,0x0000,0x0000}, /* 50: log_1_0 ID=198 */
    {0x5A55,0x555A,0x5955,0x5555,0x5555,0xDF3F,0x0000,0x0000}, /* 51: log_1_1 ID=199 */
    {0x5569,0x5955,0x5965,0x5555,0x5555,0xFCDF,0x0000,0x0000}, /* 52: log_1_2 ID=200 */
    {0x6965,0x595A,0x5555,0x5555,0x5555,0xF3DF,0x0000,0x0000}, /* 53: log_1_3 ID=201 */
    {0x556A,0x6555,0x5595,0x5555,0x5555,0xF0F7,0x0000,0x0000}, /* 54: log_1_4 ID=202 */
    {0x6699,0x6659,0x659B,0x596F,0x56BC,0xFCF0,0x0000,0x0000}, /* 55: log_1_5 ID=203 */
    {0x0000,0x0000,0x2AA0,0x3FF0,0x3FFC,0xAAAB,0x1DDD,0x1DDD}, /* 56: trk_0_0 ID=204 */
    {0x0000,0x0000,0x0000,0x02A0,0x0FFC,0xFDBC,0xFF6F,0xFF5F}, /* 57: trk_0_1 ID=205 */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0003,0x0003,0x0003}, /* 58: trk_0_2 ID=206 */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0003,0x0003,0x0003}, /* 59: trk_0_3 ID=207 */
    {0x0000,0x0000,0x2A2A,0xFFFF,0x5555,0x5555,0x5555,0x5555}, /* 60: trk_0_4 ID=208 */
    {0x0000,0x0000,0x0000,0xFFFF,0x5555,0x5555,0x5555,0x5555}, /* 61: trk_0_5 ID=209 */
    {0x0000,0x0000,0x2A00,0xFFC2,0x5545,0x5545,0x5575,0x5575}, /* 62: trk_0_6 ID=210 */
    {0x0000,0x0000,0x0000,0xA0E8,0x5F57,0x5D55,0x5757,0x5F57}, /* 63: trk_0_7 ID=211 */
    {0x1DDD,0x1DDD,0xAAAB,0x3FFC,0x3FF0,0x2AA0,0x0000,0x0000}, /* 64: trk_1_0 ID=212 */
    {0xFF5F,0xFF5F,0xFD7C,0x0FFC,0x02A0,0x0000,0x0000,0x0000}, /* 65: trk_1_1 ID=213 */
    {0x0003,0x0003,0x0003,0x0000,0x0000,0x0000,0x0000,0x0000}, /* 66: trk_1_2 ID=214 */
    {0x0003,0x0003,0x0003,0x0000,0x0000,0x0000,0x0000,0x0000}, /* 67: trk_1_3 ID=215 */
    {0x5555,0x5555,0x5555,0x5555,0x5555,0xFFFF,0x2A2A,0x0000}, /* 68: trk_1_4 ID=216 */
    {0x5555,0x5555,0x5555,0x5555,0x5555,0xFFFF,0x0000,0x0000}, /* 69: trk_1_5 ID=217 */
    {0x5575,0x5575,0x5575,0x5545,0x5545,0xFFC2,0x2A00,0x0000}, /* 70: trk_1_6 ID=218 */
    {0x5F57,0x5F57,0x5F57,0x5F55,0x5F57,0xA068,0x0000,0x0000}, /* 71: trk_1_7 ID=219 */
    {0x0000,0x0000,0x0550,0x1555,0x966A,0x9695,0xFEBF,0x9695}, /* 72: car_t0 ID=220 */
    {0x0000,0x1000,0x0550,0x5554,0x9AAA,0x66AA,0xDAFF,0x6A55}, /* 73: car_t1 ID=221 */
    {0x0000,0x0000,0x0000,0x2D50,0xFE5F,0xBE5F,0xBE5F,0xBE50}, /* 74: car_t2 ID=222 */
    {0x6696,0x5595,0x5555,0x5555,0x5555,0x5555,0x5555,0x5555}, /* 75: van_t1 ID=223 */
    {0xFEBF,0x9695,0x966A,0x1555,0x0550,0x0000,0x0000,0x0000}, /* 76: car_b0 ID=224 */
    {0xEAFF,0x6A55,0x9A55,0x5554,0x0550,0x1000,0x0000,0x0000}, /* 77: car_b1 ID=225 */
    {0xBE5A,0xBE5A,0xFE5A,0x2D50,0x0000,0x0000,0x0000,0x0000}, /* 78: car_b2 ID=226 */
    {0x5555,0x5555,0x5555,0x5555,0x5555,0x5555,0x5555,0x6995}, /* 79: van_b1 ID=227 */
    {0x0015,0x0055,0x0145,0x0105,0x5155,0x5015,0x0100,0x0405}, /* 80: sk_tl ID=228 */
    {0x5000,0x5400,0x4500,0x4100,0x5514,0x5014,0x0100,0x4040}, /* 81: sk_tr ID=229 */
    {0x0040,0x0010,0x0004,0x0001,0x0004,0x0010,0x0140,0x0140}, /* 82: sk_bl ID=230 */
    {0x0400,0x1000,0x4000,0x0000,0x4000,0x1000,0x0500,0x0500}, /* 83: sk_br ID=231 */
    {0x0015,0x0055,0x0055,0x0015,0x0500,0x0400,0x0000,0x0000}, /* 84: ex_tl ID=232 */
    {0x5400,0x5400,0x4500,0x0500,0x0140,0x0040,0x0000,0x0000}, /* 85: ex_tr ID=233 */
    {0x0000,0x0000,0x0400,0x0511,0x0155,0x0554,0x0554,0x0154}, /* 86: ex_bl ID=234 */
    {0x0000,0x0000,0x4000,0x4000,0x0000,0x0000,0x0000,0x0000}, /* 87: ex_br ID=235 */
    {0x0300,0x0C00,0x2A80,0xA5A0,0x9560,0xA5A0,0x2980,0x0100}, /* 88: fly_tl ID=236 */
    {0x00C0,0x0030,0x02A8,0x0A5A,0x0956,0x0A5A,0x0268,0x0040}, /* 89: fly_tr ID=237 */
    {0x0100,0x0540,0x1750,0x27D8,0x0AA0,0x0280,0x0000,0x0000}, /* 90: fly_bl ID=238 */
    {0x0040,0x0150,0x05D4,0x27D8,0x0AA0,0x0280,0x0000,0x0000}, /* 91: fly_br ID=239 */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0005,0x0055}, /* 92: snk_0_0 ID=240 */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x4000,0x5540}, /* 93: snk_0_1 ID=241 */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0055}, /* 94: snk_0_2 ID=242 */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x5400}, /* 95: snk_0_3 ID=243 */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* 96: snk_0_4 ID=244 */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* 97: snk_0_5 ID=245 */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* 98: snk_0_6 ID=246 */
    {0x0000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0150,0x0594}, /* 99: snk_0_7 ID=247 */
    {0x0100,0x0400,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* 100: snk_1_0 ID=248 */
    {0x1555,0x0015,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* 101: snk_1_1 ID=249 */
    {0x0555,0x5000,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* 102: snk_1_2 ID=250 */
    {0x5555,0x0155,0x0000,0x0000,0x0000,0x0000,0x0000,0x0000}, /* 103: snk_1_3 ID=251 */
    {0x0000,0x0000,0x1001,0x0405,0x0154,0x0000,0x0000,0x0000}, /* 104: snk_1_4 ID=252 */
    {0x0000,0x1554,0x5554,0x5000,0x0000,0x0000,0x0000,0x0000}, /* 105: snk_1_5 ID=253 */
    {0x5500,0x5550,0x0055,0x0005,0x0000,0x0000,0x0000,0x0000}, /* 106: snk_1_6 ID=254 */
    {0x0554,0x1540,0x5500,0x5400,0x0000,0x0000,0x0000,0x0000} /* 107: snk_1_7 ID=255 */
};

static void tiles_install(void)
{
    /* All tiles in single RAM. SysSetSystemFont fills 0-255.
       We overwrite 144+ with our tiles immediately after.
       Install order: BG tiles first (144-147), then sprites (148-255). */
    InstallTileSetAt(bg_bank,    32,  144);  /* 4 tiles   * 8 words */
    InstallTileSetAt(spr_bank,  864,  148);  /* 108 tiles * 8 words */
    InstallTileSetAt(title_tiles,960, 256);  /* 120 tiles * 8 words */
}

/* ===== PALETTES ===== */
static void pal_setup(void)
{
    /* Sprite palettes (colour 0 = transparent) */
    /* P_FROG: lt-grn / dk-grn / red-eye */
    SetPalette(SPRITE_PLANE, P_FROG,  0, RGB(8,13,6), RGB(5,10,4), RGB(10,2,3));
    /* P_LOG: brown / lt-brn / dk-brn */
    SetPalette(SPRITE_PLANE, P_LOG,   0, RGB(9,5,2),  RGB(11,6,2), RGB(5,3,3));
    /* P_TURT: red / grn / salmon */
    SetPalette(SPRITE_PLANE, P_TURT,  0, RGB(10,2,3), RGB(8,13,6), RGB(11,5,4));
    /* P_VEH: grey / white / cyan-blue */
    SetPalette(SPRITE_PLANE, P_VEH,   0, RGB(14,14,14), RGB(6,10,12), RGB(13,1,0));  /* white/blue/red */  /* white/cyan/brown for car+truck */
    /* P_SKULL: yellow / grey / - */
    /* P_SKULL=P_FROG=0, P_VAN=P_LOG=1: no extra palette writes needed */
    /* Scroll plane 2 (BG terrain) */
    SetPalette(SCR_2_PLANE, P_GRASS, RGB(0,4,0),  RGB(0,8,0),  RGB(2,12,2),  RGB(4,15,4));
    SetPalette(SCR_2_PLANE, P_WATER, RGB(0,0,6),  RGB(0,4,11), RGB(0,7,14),  RGB(5,11,15));
    SetPalette(SCR_2_PLANE, P_ROAD,  RGB(3,3,3),  RGB(6,6,6),  RGB(10,10,10),RGB(15,14,0));
    /* Scroll plane 1 (HUD) */
    SetPalette(SCR_1_PLANE, P_HUD,   RGB(0,0,0),  RGB(15,15,15),RGB(15,14,0),RGB(15,2,2));
    SetBackgroundColour(RGB(0,0,0));
    /* SCR_1 palette for title bitmap (slot 0) */
    SetPalette(SCR_1_PLANE, 0, RGB(0,0,0), RGB(1,11,0), RGB(0,6,0), RGB(8,8,0));
}

/* ===== BACKGROUND ===== */
static void bg_draw(void)
{
    u8 tx, ty, i, h;
    u16 tid; u8 pal;
    for (ty = 0; ty < TROWS; ty++) {
        for (tx = 0; tx < TCOLS; tx++) {
            /* Bezel sidebars + HUD strips: blank (font space glyph) */
            if (tx < PF_X0 || tx >= (u8)(PF_X0 + PF_COLS) ||
                ty == ROW_HUD_TOP || ty == ROW_HUD_BOT) {
                PutTile(SCR_2_PLANE, P_GRASS, tx, ty, ' ');
                continue;
            }
            if (ty == ROW_HOME) {
                h = 0;
                for (i = 0; i < NUM_HOMES; i++)
                    if (tx == g_htx[i] || tx == (u8)(g_htx[i]+1)) { h = 1; break; }
                /* Home bay: WATER tile; occupied/empty art drawn by homes_draw */
                PutTile(SCR_2_PLANE, P_GRASS, tx, ty, h ? T_WATER : T_GRASS);
                continue;
            }
            if      (ty==ROW_GTOP||ty==ROW_GBOT||ty==ROW_GBOT2) { tid=T_GRASS;  pal=P_GRASS; }
            else if (ty==ROW_MED)                 { tid=T_MEDIAN; pal=P_GRASS; }
            else if (ty>=ROW_RIV0&&ty<=ROW_RIV5) { tid=T_WATER;  pal=P_WATER; }
            else if (ty>=ROW_RD0 &&ty<=ROW_RD5)  { tid=T_ROAD;   pal=P_ROAD;  }
            else                                  { tid=T_GRASS;  pal=P_GRASS; }
            PutTile(SCR_2_PLANE, pal, tx, ty, tid);
        }
    }
}

/* Draw home tiles on scroll plane - no sprites needed, they're static */
static void homes_draw(void)
{
    u8 i;
    u16 tl, tr, bl, br;
    for (i = 0; i < NUM_HOMES; i++) {
        if (g_homes & (1u<<i)) {
            tl=T_HOCC_TL; tr=T_HOCC_TR; bl=T_HOCC_BL; br=T_HOCC_BR;
        } else {
            tl=T_HEMP_TL; tr=T_HEMP_TR; bl=T_HEMP_BL; br=T_HEMP_BR;
        }
        PutTile(SCR_2_PLANE, P_TURT, g_htx[i],         ROW_HOME, tl);
        PutTile(SCR_2_PLANE, P_TURT, (u8)(g_htx[i]+1), ROW_HOME, tr);
        PutTile(SCR_2_PLANE, P_TURT, g_htx[i],         ROW_GTOP, bl);
        PutTile(SCR_2_PLANE, P_TURT, (u8)(g_htx[i]+1), ROW_GTOP, br);
    }
}


/* ===== OBJECTS ===== */
static u8 ocols(u8 t) {
    if (t==OBJ_LOG_L)  return 4;  /* 32px */
    if (t==OBJ_TRUCK)  return 2;  /* 16px */
    if (t==OBJ_CAR)    return 3;  /* 24px - wider, more visible */
    if (t==OBJ_VAN)    return 2;  /* 16px */
    return 2; /* LOG_S=16px, TURT=16px */
}

static void obj_add(u8 type, u8 row, u8 start_x, s8 dx)
{
    Obj *o;
    if (g_nobj >= MAX_OBJS) return;
    o = &g_obj[g_nobj++];
    o->type = type;
    o->row  = row;
    o->px   = (u16)(PX_BIAS + (u16)start_x);
    o->dx   = dx;
    o->w    = (u8)(ocols(type) * TW);
}

/* Level config: speed (dx magnitude), timer, fly frequency */
/* Levels 1-10; level 11+ wraps back to 1 */
static const u8  lvl_speed[10]    = {1,1,1,2,2,2,3,3,3,4};
static const u16 lvl_timer[10]    = {1800,1600,1500,1300,1200,1100,1000,950,900,800};
static const u16 lvl_fly_freq[10] = {500,450,400,380,350,320,300,280,260,240};
/* Log widths per level: {riv1_cols, riv3_cols, riv4_cols} */
/* Level 1: 5,4,4  Level 2: 4,4,4  Level 3-4: 4,3,4  Level 5-6: 3,3,3  7+: 3,2,2 */
static const u8 lvl_log1[10] = {5,4,4,4,3,3,3,3,3,3};  /* RIV1 long log cols */
static const u8 lvl_log2[10] = {4,4,3,3,3,3,2,2,2,2};  /* RIV3 log cols */
static const u8 lvl_log3[10] = {4,4,4,3,3,3,3,2,2,2};  /* RIV4 log cols */
/* Turtle dive interval (frames). 0 = never dives. */
static const u16 lvl_dive[10] = {0,0,180,150,120,100,80,70,60,50};

static u8 lvl_idx(void) {
    u8 idx = (u8)(g_level - 1u);
    if (idx >= 10u) idx = (u8)(idx % 10u);
    return idx;
}

/* Konami code sequence: UP UP DN DN LT RT LT RT B A */
static const u8 konami_seq[10] = {
    J_UP, J_UP, J_DOWN, J_DOWN,
    J_LEFT, J_RIGHT, J_LEFT, J_RIGHT,
    J_B, J_A
};
static u8 g_konami_pos;   /* progress through sequence */
static u8 g_cheat_on;     /* cheat active this session */

/* ===== HI-SCORE SAVE/LOAD =====
 * TODO: implement using NGPC flash BIOS once vector numbers confirmed.
 * VECT_FLASHWRITE / VECT_FLASHERS are defined in ngpc.h but have no values.
 * Ref: TLCS-900H BIOS vectors, SNK hardware manual.
 * For now: hi-score lives in RAM only (survives session, lost on power off).
 */
static void hiscore_save(void)
{
    /* stub - no-op until flash vector numbers available */
}

static void hiscore_load(void)
{
    /* stub - g_hiscore stays 0 on boot until flash implemented */
    g_hiscore = 0;
}


/* ===== SOUND =====
 * T6W28 via ameliandev sound driver.
 * InstallSoundDriver() + InstallSounds() called once at boot.
 * PlaySound() is 1-indexed.
 * Channels: 0,1=tone  2=noise
 * SOUNDEFFECT: {Ch, Len, Repeat, InitTone, ToneStep, ToneSpd, ToneOWB,
 *               ToneLo, ToneHi, InitVol, VolStep, VolSpd, VolOWB, VolLo, VolHi}
 */
static const SOUNDEFFECT frog_sounds[] = {
    /* 0: hop     */ {0, 2, 0, 0x0200, 0x0040, 2, 0, 0x0100, 0x0400, 10, 4, 1, 0,  0, 15},
    /* 1: splash  */ {2, 6, 0, 0x0030, 0x0008, 2, 0, 0x0010, 0x0080, 15, 2, 1, 0,  0, 15},
    /* 2: land    */ {0, 5, 0, 0x0100, 0x0060, 1, 0, 0x0080, 0x0300, 13, 1, 2, 0,  0, 15},
    /* 3: fly     */ {1, 4, 0, 0x0280, 0x0080, 1, 0, 0x0180, 0x0400, 14, 3, 1, 0,  0, 15},
    /* 4: levelup */ {0, 8, 0, 0x0080, 0x0050, 1, 0, 0x0060, 0x0400, 15, 1, 3, 0,  0, 15},
    /* 5: tick    */ {1, 2, 0, 0x0300, 0x0010, 3, 0, 0x0280, 0x0380, 8,  4, 1, 0,  0, 15}
};
#define NUM_SOUNDS 6

static void sfx_play(u8 sfx_id)
{
    if (sfx_id < NUM_SOUNDS)
        PlaySound((u8)(sfx_id + 1));  /* PlaySound is 1-indexed */
}

#define SFX_HOP      0
#define SFX_SPLASH   1
#define SFX_LAND     2
#define SFX_FLY      3
#define SFX_LEVELUP  4
#define SFX_TICK     5


static void obj_spawn(void)
{
    s8 sp, sn;
    u8 l1, l2, l3;
    g_nobj = 0;
    sp = (s8) lvl_speed[lvl_idx()];
    sn = (s8)(0 - sp);
    /* Per-level log widths */
    l1 = lvl_log1[lvl_idx()];
    l2 = lvl_log2[lvl_idx()];
    l3 = lvl_log3[lvl_idx()];
    /* River: 6 lanes */
    obj_add(OBJ_TURT,  ROW_RIV0,   0, sn);
    obj_add(OBJ_LOG_L, ROW_RIV1,   0, sp);
    obj_add(OBJ_TURT,  ROW_RIV2,  40, sn);
    obj_add(OBJ_LOG_L, ROW_RIV3,   0, sp);
    obj_add(OBJ_LOG_L, ROW_RIV4,  20, sn);
    obj_add(OBJ_TURT,  ROW_RIV5,  80, sp);
    /* Override log widths per level (in pixels = cols * TW) */
    g_obj[1].w = (u8)(l1 * TW);   /* RIV1 log */
    g_obj[3].w = (u8)(l2 * TW);   /* RIV3 log */
    g_obj[4].w = (u8)(l3 * TW);   /* RIV4 log */
    /* Road: 4 lanes with vehicles */
    sp = (s8)(sp > 1 ? sp + 1 : sp);
    sn = (s8)(0 - sp);
    obj_add(OBJ_TRUCK, ROW_RD1,  10, sn);
    obj_add(OBJ_CAR,   ROW_RD2,   0, sp);
    obj_add(OBJ_CAR,   ROW_RD4, 100, sn);
}

static void obj_update(void)
{
    u8 i;
    Obj *o;
    u16 right_wrap;  /* = PX_BIAS + SCR_W = 256+160 = 416 */
    u16 left_wrap;   /* = PX_BIAS - obj_width */

    right_wrap = (u16)(PX_BIAS + PF_W);   /* 368: playfield right edge */

    for (i = 0; i < g_nobj; i++) {
        o = &g_obj[i];
        if (o->dx > 0) {
            o->px++;
            /* Fully off right edge: right edge of obj >= screen right */
            if (o->px >= right_wrap) {
                /* Re-enter from left: left edge = -(obj_width) = PX_BIAS - w */
                o->px = (u16)(PX_BIAS - (u16)o->w);
            }
        } else {
            /* dx < 0: moving left */
            if (o->px == 0) {
                /* Wrap: re-enter from right */
                o->px = (u16)(right_wrap - 1u);
            } else {
                o->px--;
            }
            /* Fully off left: left edge px < PX_BIAS - w */
            left_wrap = (u16)(PX_BIAS - (u16)o->w);
            if (o->px < left_wrap) {
                o->px = (u16)(right_wrap - 1u);
            }
        }
    }
}

static void obj_draw(void)
{
    u8 i, c, nc, spr, spy, sx, pal;
    u8 is_river;
    u16 col_px, top_id, bot_id;
    Obj *o;

    spr = SL_OBJ;
    for (i = 0; i < g_nobj; i++) {
        o   = &g_obj[i];
        nc  = (o->type==OBJ_LOG_L) ? (u8)(o->w / TW) : ocols(o->type);
        is_river = (o->type==OBJ_LOG_S||o->type==OBJ_LOG_L||o->type==OBJ_TURT);

        /* River sprites: 16px tall, centred on row */
        /* Road sprites:  8px tall, top of row */
        spy = (u8)(o->row * TH);
        if (is_river && spy >= 4u) spy -= 4u;

        for (c = 0; c < nc; c++) {
            if (spr+1 >= (u8)SL_MAX) break;

            col_px = (u16)(o->px + (u16)(c * TW));
            /* Draw only columns fully inside the playfield window, so
               sprites never overlap the bezel; edge columns pop in/out
               tile-by-tile (they slide under the bezel, arcade-style). */
            if (col_px >= PX_BIAS && col_px <= (u16)(PX_BIAS + PF_W - 8u)) {
                sx = (u8)((col_px - PX_BIAS) + PF_PX0);

                switch (o->type) {
                    case OBJ_LOG_L:
                        top_id = (u16)(T_LOG_BASE + c);
                        bot_id = (u16)(T_LOG_BASE + 6 + c);
                        pal = P_LOG; break;
                    case OBJ_LOG_S:
                        top_id = (u16)(T_LOGS_BASE + c);
                        bot_id = (u16)(T_LOG_BASE + 10 + c);
                        pal = P_LOG; break;
                    case OBJ_TURT:
                        if (g_diving) {
                            top_id = (u16)(T_TS_TL + c);
                            bot_id = (u16)(T_TS_TL + 2 + c);
                        } else if (g_frame & 32) {
                            top_id = (u16)(T_T1_TL + c);
                            bot_id = (u16)(T_T1_TL + 2 + c);
                        } else {
                            top_id = (u16)(T_T0_TL + c);
                            bot_id = (u16)(T_T0_TL + 2 + c);
                        }
                        pal = P_TURT; break;
                    case OBJ_TRUCK:
                        /* Brown cab cols 0-1, P_LOG palette */
                        top_id = (u16)(T_TRK_BASE + c);
                        bot_id = (u16)(T_TRK_BASE + 8 + c);
                        pal = P_LOG; break;
                    case OBJ_VAN:
                        top_id = (u16)(T_VAN_BASE + c);
                        bot_id = (u16)(T_VAN_BASE + 4 + c);
                        pal = P_VAN; break;
                    default: /* CAR */
                        top_id = (u16)(T_CAR_BASE + c);
                        bot_id = (u16)(T_CAR_BASE + 4 + c);
                        pal = P_VEH; break;
                }

                /* Both river and road: draw 16px tall (top+bot) */
                SetSprite(spr,   top_id, 0, sx, spy,         pal);
                SetSprite(spr+1, bot_id, 0, sx, (u8)(spy+8), pal);
                SpriteControl(spr,   SPR_FRONT, 0);
                SpriteControl(spr+1, SPR_FRONT, 0);
            } else {
                UnsetSprite(spr);
                UnsetSprite(spr+1);
            }
            spr += 2;
        }
    }
    while (spr < (u8)SL_MAX) UnsetSprite(spr++);
}


/* ===== FROG ===== */
static void frog_reset(void)
{
    g_fx    = (u8)(FROG_TX * TW);
    g_fy    = (u8)(FROG_TY * TH);
    g_fdir  = DIR_UP;
    g_fanim = 0;
    g_riding  = 0;
    g_ride_dx = 0;
}

static void frog_draw(void)
{
    u16 tl, tr, bl, br;
    u8 pal;
    u8 anim;

    pal  = P_FROG;
    anim = g_fanim;

    if (g_state == GS_DYING) {
        /* Alternate skull/explosion */
        if (g_dying_t & 8) {
            tl=T_DTH_TL; tr=T_DTH_TR; bl=T_DTH_BL; br=T_DTH_BR;
            pal = P_SKULL;
        } else {
            tl=T_SK_TL; tr=T_SK_TR; bl=T_SK_BL; br=T_SK_BR;
            pal = P_SKULL;
        }
    } else {
        switch (g_fdir) {
            case DIR_DN:
                tl=anim?T_FU1_TL:T_FD_TL; tr=anim?T_FU1_TR:T_FD_TR;
                bl=anim?T_FU1_BL:T_FD_BL; br=anim?T_FU1_BR:T_FD_BR; break;
            case DIR_LT:
                tl=anim?T_FL_TL:T_FL_TL; tr=anim?T_FL_TR:T_FL_TR;
                bl=anim?T_FL_BL:T_FL_BL; br=anim?T_FL_BR:T_FL_BR; break;
            case DIR_RT:
                tl=anim?T_FR1_TL:T_FR0_TL; tr=anim?T_FR1_TR:T_FR0_TR;
                bl=anim?T_FR1_BL:T_FR0_BL; br=anim?T_FR1_BR:T_FR0_BR; break;
            default: /* UP */
                tl=anim?T_FU1_TL:T_FU0_TL; tr=anim?T_FU1_TR:T_FU0_TR;
                bl=anim?T_FU1_BL:T_FU0_BL; br=anim?T_FU1_BR:T_FU0_BR; break;
        }
    }

    SetSprite(SL_FROG+0, tl, 0, g_fx,       g_fy,         pal);
    SetSprite(SL_FROG+1, bl, 0, g_fx,       (u8)(g_fy+8), pal);
    SetSprite(SL_FROG+2, tr, 0, (u8)(g_fx+8), g_fy,         pal);
    SetSprite(SL_FROG+3, br, 0, (u8)(g_fx+8), (u8)(g_fy+8), pal);
    SpriteControl(SL_FROG+0, SPR_FRONT, 0);
    SpriteControl(SL_FROG+1, SPR_FRONT, 0);
    SpriteControl(SL_FROG+2, SPR_FRONT, 0);
    SpriteControl(SL_FROG+3, SPR_FRONT, 0);
}

/* ===== HUD ===== */
/* HUD sprite slots: slots 60-62 = up to 3 life-frog sprites */
#define SL_LIFE0  56  /* life frogs: slots 56-58 */
#define SL_LIFE1  57
#define SL_LIFE2  58

static void hud_draw(void)
{
    u8 f, i;
    u16 t;
    char b[6];
    u8 hud_y;

    /* --- Top strip (row 0): 1P score left, HI right, arcade-style --- */
    PrintString(SCR_1_PLANE, P_HUD, 0, ROW_HUD_TOP, "1P");
    b[0]=(u8)('0'+(g_score/10000)%10);
    b[1]=(u8)('0'+(g_score/1000)%10);
    b[2]=(u8)('0'+(g_score/100)%10);
    b[3]=(u8)('0'+(g_score/10)%10);
    b[4]=(u8)('0'+g_score%10); b[5]=0;
    PrintString(SCR_1_PLANE, P_HUD, 3, ROW_HUD_TOP, b);
    PrintString(SCR_1_PLANE, P_HUD, 12, ROW_HUD_TOP, "HI");
    b[0]=(u8)('0'+(g_hiscore/10000)%10);
    b[1]=(u8)('0'+(g_hiscore/1000)%10);
    b[2]=(u8)('0'+(g_hiscore/100)%10);
    b[3]=(u8)('0'+(g_hiscore/10)%10);
    b[4]=(u8)('0'+g_hiscore%10); b[5]=0;
    PrintString(SCR_1_PLANE, P_HUD, 15, ROW_HUD_TOP, b);

    /* --- Bottom strip (row 18): level, timer bar --- */
    PrintString(SCR_1_PLANE, P_HUD, 4, ROW_HUD_BOT, "P");
    b[0]=(u8)('0'+(g_level/10)%10);
    b[1]=(u8)('0'+g_level%10); b[2]=0;
    PrintString(SCR_1_PLANE, P_HUD, 5, ROW_HUD_BOT, b);

    f=0; t=g_timer;
    while (t>=300u && f<6u) { t-=300u; f++; }
    PrintString(SCR_1_PLANE, P_HUD, 12, ROW_HUD_BOT, "[");
    for (i=0;i<6;i++) {
        char ch[2]; ch[0]=(i<f)?'=':' '; ch[1]=0;
        PrintString(SCR_1_PLANE, P_HUD, (u8)(13+i), ROW_HUD_BOT, ch);
    }
    PrintString(SCR_1_PLANE, P_HUD, 19, ROW_HUD_BOT, "]");

    /* Lives as frog sprites: bottom-left corner (x=0,8,16) */
    hud_y = (u8)(ROW_HUD_BOT * TH);
    UnsetSprite(SL_LIFE0); UnsetSprite(SL_LIFE1); UnsetSprite(SL_LIFE2);
    if (g_lives >= 1) {
        SetSprite(SL_LIFE0, T_FU0_TL, 0, 0u, hud_y, P_FROG);
        SpriteControl(SL_LIFE0, SPR_FRONT, 0);
    }
    if (g_lives >= 2) {
        SetSprite(SL_LIFE1, T_FU0_TL, 0, 8u, hud_y, P_FROG);
        SpriteControl(SL_LIFE1, SPR_FRONT, 0);
    }
    if (g_lives >= 3) {
        SetSprite(SL_LIFE2, T_FU0_TL, 0, 16u, hud_y, P_FROG);
        SpriteControl(SL_LIFE2, SPR_FRONT, 0);
    }
}
/* ===== FLY ===== */
static void fly_hide(void)
{
    g_fly_home = 0xFFu;
    UnsetSprite(SL_FLY0); UnsetSprite(SL_FLY1);
    UnsetSprite(SL_FLY2); UnsetSprite(SL_FLY3);
}

static void fly_draw(void)
{
    u8 hx, hy;
    if (g_fly_home == 0xFFu) return;
    hx = (u8)(g_htx[g_fly_home] * TW);
    hy = (u8)(ROW_HOME * TH);
    /* Draw fly as 2x2 sprite (top-left, top-right, bot-left, bot-right) */
    SetSprite(SL_FLY0, T_FLY_TL, 0, hx,       hy,       P_SKULL);
    SetSprite(SL_FLY1, T_FLY_TR, 0, (u8)(hx+8), hy,       P_SKULL);
    SetSprite(SL_FLY2, T_FLY_BL, 0, hx,       (u8)(hy+8), P_SKULL);
    SetSprite(SL_FLY3, T_FLY_BR, 0, (u8)(hx+8), (u8)(hy+8), P_SKULL);
    SpriteControl(SL_FLY0, SPR_FRONT, 0); SpriteControl(SL_FLY1, SPR_FRONT, 0);
    SpriteControl(SL_FLY2, SPR_FRONT, 0); SpriteControl(SL_FLY3, SPR_FRONT, 0);
}

static void fly_update(void)
{
    u8 candidates[NUM_HOMES];
    u8 nc, i;
    if (g_fly_home != 0xFFu) return;  /* already active */
    if (g_fly_timer > 0) { g_fly_timer--; return; }
    /* Spawn fly on a random empty home */
    nc = 0;
    for (i = 0; i < NUM_HOMES; i++) {
        if (!(g_homes & (1u<<i))) candidates[nc++] = i;
    }
    if (nc == 0) return;  /* all homes filled */
    /* Simple pseudo-random: use frame counter */
    g_fly_home = candidates[g_frame % nc];
    g_fly_timer = lvl_fly_freq[lvl_idx()];
}

static void fly_check_collect(void)
{
    u8 ftx;
    if (g_fly_home == 0xFFu) return;
    if ((u8)(g_fy / TH) != ROW_HOME) return;
    ftx = (u8)((g_fx + 8) / TW);
    if (ftx == g_htx[g_fly_home] || ftx == (u8)(g_htx[g_fly_home]+1)) {
        /* Collected! */
        sfx_play(SFX_FLY);
        g_score += 200;
        fly_hide();
        g_fly_timer = lvl_fly_freq[lvl_idx()];
    }
}

/* ===== COLLISION ===== */
/* ox_biased = object's biased px; frog centre needs to be within [ox .. ox+w) */
static u8 hits(u16 ox_b, u8 ow)
{
    u16 fx_b;  /* frog centre as biased value */
    u16 obj_r; /* right edge of object */
    fx_b  = (u16)(PX_BIAS + (u16)(g_fx - PF_PX0) + 8u); /* frog centre, playfield space */
    obj_r = (u16)(ox_b + (u16)ow);
    return (fx_b >= ox_b && fx_b < obj_r) ? 1u : 0u;
}

static void frog_kill(void) { sfx_play(SFX_SPLASH); g_state=GS_DYING; g_dying_t=0; }

static void collide(void)
{
    u8 fty, ftx, i, on_p;
    Obj *o;

    fty = (u8)(g_fy / TH);

    /* Home row */
    if (fty == ROW_HOME) {
        ftx = (u8)((g_fx + 8) / TW); /* centre tile */
        for (i = 0; i < NUM_HOMES; i++) {
            /* Each home is 2 tiles wide: g_htx[i] and g_htx[i]+1 */
            if (ftx == g_htx[i] || ftx == (u8)(g_htx[i]+1)) {
                if (g_homes & (1u<<i)) { frog_kill(); }
                else {
                    sfx_play(SFX_LAND);
                    g_homes |= (1u<<i);
                    g_score += 50;
                    homes_draw();
                    if (g_homes == 0x1Fu) { sfx_play(SFX_LEVELUP); g_score+=200; g_state=GS_LEVELUP; g_dying_t=0; }
                    else { frog_reset(); hud_draw(); }
                }
                return;
            }
        }
        frog_kill(); return;  /* landed between homes */
    }

    /* Safe zones */
    if (fty==ROW_GTOP||fty==ROW_GBOT||fty==ROW_GBOT2||fty==ROW_MED||fty>=ROW_HUD_BOT) {
        g_riding=0; g_ride_dx=0; return;
    }

    /* River */
    if (fty>=ROW_RIV0 && fty<=ROW_RIV5) {
        on_p=0; g_riding=0; g_ride_dx=0;
        for (i=0;i<g_nobj;i++) {
            o=&g_obj[i];
            if (o->row!=fty) continue;
            if (o->type!=OBJ_LOG_S&&o->type!=OBJ_LOG_L&&o->type!=OBJ_TURT) continue;
            if (hits(o->px, o->w)) { on_p=1; g_riding=1; g_ride_dx=o->dx; break; }
        }
        if (!on_p) frog_kill();
        return;
    }

    /* Road */
    if (fty>=ROW_RD0 && fty<=ROW_RD5) {
        g_riding=0; g_ride_dx=0;
        for (i=0;i<g_nobj;i++) {
            o=&g_obj[i];
            if (o->row!=fty) continue;
            if (o->type!=OBJ_CAR&&o->type!=OBJ_TRUCK&&o->type!=OBJ_VAN) continue;
            if (hits(o->px, o->w)) { frog_kill(); return; }
        }
    }
}

/* ===== SCREENS ===== */
static void scr_clear(void)
{
    u8 j;
    ClearScreen(SCR_1_PLANE);
    ClearScreen(SCR_2_PLANE);
    for (j=0;j<64;j++) UnsetSprite(j);
}

static void scr_title(void)
{
    u8 tx, ty;
    char b[8];
    scr_clear();
    /* Title bitmap rows 0-5 */
    for (ty = 0; ty < TITLE_ROWS; ty++)
        for (tx = 0; tx < TITLE_COLS; tx++)
            PutTile(SCR_1_PLANE, 0, tx, ty,
                    (u16)(TITLE_TILE_BASE + ty * TITLE_COLS + tx));
    PrintString(SCR_1_PLANE, P_HUD,  0, 7, "CROSS ROAD AND RIVER");
    PrintString(SCR_1_PLANE, P_HUD,  0, 8, "RIDE LOGS AND TURTLES");
    PrintString(SCR_1_PLANE, P_HUD,  0, 9, "AVOID CARS AND WATER");
    PrintString(SCR_1_PLANE, P_HUD,  2,11, "FILL ALL 5 HOMES");
    /* Hi-score */
    /* Hi-score centred: "HI:XXXXX" = 8 chars, col=(20-8)/2=6 */
    PrintString(SCR_1_PLANE, P_HUD,  6,13, "HI:");
    b[0]=(u8)('0'+(g_hiscore/10000)%10);
    b[1]=(u8)('0'+(g_hiscore/1000)%10);
    b[2]=(u8)('0'+(g_hiscore/100)%10);
    b[3]=(u8)('0'+(g_hiscore/10)%10);
    b[4]=(u8)('0'+g_hiscore%10); b[5]=0;
    PrintString(SCR_1_PLANE, P_HUD,  9,13, b);
    PrintString(SCR_1_PLANE, P_HUD,  2,15, "PRESS A TO START");
    PrintString(SCR_1_PLANE, P_HUD,  2,17, "BY UNDERSCORE42");
}
static void scr_gameover(void)
{
    char b[8];
    scr_clear();
    PrintString(SCR_1_PLANE, P_HUD, 5, 4, "GAME OVER");
    PrintString(SCR_1_PLANE, P_HUD, 1, 7, "SCORE:");
    b[0]=(u8)('0'+(g_score/10000)%10);
    b[1]=(u8)('0'+(g_score/1000)%10);
    b[2]=(u8)('0'+(g_score/100)%10);
    b[3]=(u8)('0'+(g_score/10)%10);
    b[4]=(u8)('0'+g_score%10); b[5]=0;
    PrintString(SCR_1_PLANE, P_HUD, 7, 7, b);
    if (g_score > g_hiscore) {
        g_hiscore = g_score;
        hiscore_save();
        PrintString(SCR_1_PLANE, P_HUD, 2,10, "NEW HI SCORE!");
    }
    PrintString(SCR_1_PLANE, P_HUD, 1,12, "BEST:");
    b[0]=(u8)('0'+(g_hiscore/10000)%10);
    b[1]=(u8)('0'+(g_hiscore/1000)%10);
    b[2]=(u8)('0'+(g_hiscore/100)%10);
    b[3]=(u8)('0'+(g_hiscore/10)%10);
    b[4]=(u8)('0'+g_hiscore%10); b[5]=0;
    PrintString(SCR_1_PLANE, P_HUD, 6,12, b);
    PrintString(SCR_1_PLANE, P_HUD, 1,15, "A:RETRY  B:TITLE");
}
static void scr_levelup(void)
{
    char b[4];
    scr_clear();
    PrintString(SCR_1_PLANE, P_HUD, 2, 5, "LEVEL COMPLETE!");
    PrintString(SCR_1_PLANE, P_HUD, 3, 8, "NEXT: POND ");
    b[0]=(u8)('0'+(g_level/10)%10);
    b[1]=(u8)('0'+g_level%10); b[2]=0;
    PrintString(SCR_1_PLANE, P_HUD,14, 8, b);
    PrintString(SCR_1_PLANE, P_HUD, 2,11, "PRESS A TO GO");
}
static void scr_win(void)
{
    char b[8];
    scr_clear();
    PrintString(SCR_1_PLANE, P_HUD, 2, 4, "ALL FROGS HOME!");
    PrintString(SCR_1_PLANE, P_HUD, 4, 6, "WELL DONE!");
    if (g_score > g_hiscore) {
        g_hiscore = g_score;
        hiscore_save();
        PrintString(SCR_1_PLANE, P_HUD, 3, 9, "NEW HI SCORE!");
    }
    PrintString(SCR_1_PLANE, P_HUD, 1,11, "BEST:");
    b[0]=(u8)('0'+(g_hiscore/10000)%10);
    b[1]=(u8)('0'+(g_hiscore/1000)%10);
    b[2]=(u8)('0'+(g_hiscore/100)%10);
    b[3]=(u8)('0'+(g_hiscore/10)%10);
    b[4]=(u8)('0'+g_hiscore%10); b[5]=0;
    PrintString(SCR_1_PLANE, P_HUD, 6,11, b);
    PrintString(SCR_1_PLANE, P_HUD, 2,15, "PRESS A TO PLAY AGAIN");
}
/* ===== GAME START ===== */
static void level_start(void)
{
    u8 j;
    g_homes=0;
    g_timer=lvl_timer[lvl_idx()];
    g_frame=0; g_state=GS_PLAY;
    g_fly_home=0xFFu; g_fly_timer=lvl_fly_freq[lvl_idx()];
    g_dive_timer=0; g_diving=0;
    fly_hide();
    obj_spawn(); frog_reset();
    for (j=0;j<60;j++) UnsetSprite(j);
    ClearScreen(SCR_1_PLANE);
    bg_draw(); homes_draw(); hud_draw();
}

static void game_start(void)
{
    u8 j;
    g_lives=MAX_LIVES; g_score=0; g_homes=0; g_level=1;
    g_fly_home=0xFFu; g_fly_timer=lvl_fly_freq[0];
    g_dive_timer=0; g_diving=0;
    g_timer=lvl_timer[0]; g_frame=0; g_state=GS_PLAY;
    obj_spawn(); frog_reset();
    for (j=0;j<64;j++) UnsetSprite(j);
    ClearScreen(SCR_1_PLANE);
    bg_draw();
    homes_draw();
    hud_draw();
}

/* ===== UPDATE ===== */
static void upd_title(void)
{
    u8 pressed;
    g_pad_cur=(u8)(JOYPAD&0x7F);
    pressed=(u8)(g_pad_cur&~g_pad_prev);

    /* Konami code check */
    if (pressed) {
        if (pressed == konami_seq[g_konami_pos]) {
            g_konami_pos++;
            if (g_konami_pos >= 10u) {
                g_konami_pos = 0;
                g_cheat_on = 1;
                /* Flash hi-score display as confirmation */
                PrintString(SCR_1_PLANE, P_HUD, 4, 13, "** CHEAT ON **");
            }
        } else {
            /* Wrong key - reset unless it matches start of sequence */
            g_konami_pos = (pressed == konami_seq[0]) ? 1u : 0u;
        }
        /* A still starts game */
        if (pressed & J_A) {
            if (g_cheat_on) {
                g_lives = 30;  /* will be set in game_start, override after */
            }
            game_start();
            if (g_cheat_on) g_lives = 30;
        }
    }
    g_pad_prev=g_pad_cur;
}

static void upd_play(void)
{
    u8 pressed;
    u16 nx;

    if (g_timer>0) {
        g_timer--;
        if (g_timer == 300u || g_timer == 200u || g_timer == 100u)
            sfx_play(SFX_TICK);
    } else { frog_kill(); return; }

    /* Platform carry: update frog biased x */
    if (g_riding) {
        nx = (u16)(PX_BIAS + (u16)(g_fx - PF_PX0));
        if (g_ride_dx > 0) {
            nx++;
            if (nx >= (u16)(PX_BIAS + PF_W - 16u)) { frog_kill(); return; }
        } else {
            if (nx <= PX_BIAS) { frog_kill(); return; }
            nx--;
        }
        g_fx = (u8)((nx - PX_BIAS) + PF_PX0);
    }

    g_pad_cur=(u8)(JOYPAD&0x7F);
    pressed=(u8)(g_pad_cur&~g_pad_prev);
    g_pad_prev=g_pad_cur;

    if (pressed&J_UP) {
        sfx_play(SFX_HOP);
        if (g_fy > (u8)(ROW_HOME*TH)) g_fy -= TH;
        g_fdir=DIR_UP; g_fanim^=1;
        if (g_fy <= (u8)(ROW_GBOT*TH)) g_score+=10;
    } else if (pressed&J_DOWN) {
        sfx_play(SFX_HOP);
        if (g_fy < (u8)(ROW_GBOT*TH)) { g_fy+=TH; }
        g_fdir=DIR_DN; g_fanim^=1;
    } else if (pressed&J_LEFT) {
        sfx_play(SFX_HOP);
        if (g_fx >= (u8)(PF_PX0 + TW)) g_fx-=TW;
        g_fdir=DIR_LT; g_fanim^=1;
    } else if (pressed&J_RIGHT) {
        sfx_play(SFX_HOP);
        if (g_fx < (u8)(PF_PX0 + PF_W - 16u)) g_fx+=TW;
        g_fdir=DIR_RT; g_fanim^=1;
    }

    obj_update();
    fly_update();
    /* Turtle dive update */
    if (lvl_dive[lvl_idx()] > 0u) {
        g_dive_timer++;
        if (g_dive_timer >= lvl_dive[lvl_idx()]) {
            g_dive_timer = 0;
            g_diving ^= 1;
            /* Kill frog if riding a submerging turtle */
            if (g_diving && g_riding) {
                u8 fty = (u8)(g_fy / TH);
                u8 ii;
                for (ii=0; ii<g_nobj; ii++) {
                    if (g_obj[ii].type==OBJ_TURT && g_obj[ii].row==fty) {
                        frog_kill(); break;
                    }
                }
            }
        }
    }
    collide();
    fly_check_collect();
    fly_draw();

    if ((g_frame&3)==0) hud_draw();
    obj_draw();
    frog_draw();
    g_frame++;
}

static void upd_dying(void)
{
    frog_draw();
    g_dying_t++;
    if (g_dying_t > 48) {
        g_lives--;
        if (g_lives==0) { g_state=GS_GAMEOVER; scr_gameover(); }
        else { g_timer=TIMER_MAX; g_state=GS_PLAY; frog_reset(); hud_draw(); }
    }
}

static void upd_levelup(void)
{
    u8 pressed;
    g_pad_cur=(u8)(JOYPAD&0x7F);
    pressed=(u8)(g_pad_cur&~g_pad_prev);
    if (pressed & J_A) {
        g_level++;
        if (g_level > 10u) g_level = 1u;
        level_start();
    }
    if (pressed & J_B) { g_state=GS_TITLE; scr_title(); }
    g_pad_prev=g_pad_cur;
}

static void upd_go(void)
{
    u8 pressed;
    g_pad_cur=(u8)(JOYPAD&0x7F);
    pressed=(u8)(g_pad_cur&~g_pad_prev);
    if (pressed & J_A) game_start();
    if (pressed & J_B) { g_state=GS_TITLE; scr_title(); }
    g_pad_prev=g_pad_cur;
}

/* ===== MAIN ===== */
void main(void)
{
    u8 j;
    InitNGPC();
    for (j=0;j<64;j++) UnsetSprite(j);
    InstallSoundDriver();
    InstallSounds(frog_sounds, NUM_SOUNDS);
    SysSetSystemFont();   /* ONCE - never again */
    tiles_install();
    pal_setup();
    g_state=GS_TITLE; g_pad_prev=0;
    hiscore_load();  /* restore saved hi-score */
    g_konami_pos=0; g_cheat_on=0;
    scr_title();
    while (1) {
        WaitVsync();
        /* Show level up screen on transition */
        if (g_state == GS_LEVELUP && g_dying_t == 0) {
            scr_levelup();
            g_dying_t = 1;  /* mark screen shown */
        }
        switch (g_state) {
            case GS_TITLE:    upd_title();   break;
            case GS_PLAY:     upd_play();    break;
            case GS_DYING:    upd_dying();   break;
            case GS_GAMEOVER: upd_go();      break;
            case GS_WIN:      upd_go();      break;
            case GS_LEVELUP:  upd_levelup(); break;
        }
    }
}
