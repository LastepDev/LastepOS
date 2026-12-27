/* LastepOS 1.0 - графическая оболочка: дизайн «Liquid Glass».
 * Скруглённые окна с «светофором» и тенями, строка меню сверху, плавающая панель-док по центру
 * с кнопкой «Пуск», стеклянные (размытые) панели, меню «Пуск» с поиском, 11 приложений.
 * Файл не зависит от железа: рисует в буфер, события получает через gui_*(). */
#include "gui.h"
#include "font.h"
#include "i18n.h"
#include "logo.h"
#include "progs.h"

/* ================= константы ================= */
#define MBAR_H    26            /* строка меню */
#define BORDER    1
#define TITLE_H   30
#define MAXW      12
#define TCOLS     78
#define TROWS     22
#define LINEMAX   70
#define NFILES    12
#define FSIZE     2000
#define NOTE_MAX  FSIZE
#define PW        400           /* холст Paint */
#define PH        260

#define DOCK_CELL 48
#define DOCK_H    56
#define DOCK_Y    (SH - 24)
#define RAILR     74            /* правый край боковой панели */
#define SM_W      600           /* меню «Пуск» */
#define SM_H      462

#define K_LEFT  0xE001
#define K_RIGHT 0xE002
#define K_UP    0xE003
#define K_DOWN  0xE004
#define K_DEL   0xE005
#define K_HOME  0xE006
#define K_END   0xE007

/* палитра интерфейса */
#define C_FACE   c_face
#define C_TITLE  c_title
#define C_TITLE_I c_titlei
#define C_SEP    c_sep
#define C_BTN    c_btn
#define C_BTN_D  c_btnd
#define C_BORDER c_border
#define C_FIELD  c_field
#define C_TEXT   c_text
#define C_DIM    c_dim
static u32 c_face, c_title, c_titlei, c_sep, c_btn, c_btnd, c_border, c_field, c_text, c_dim, gt_bar, gt_dd, gt_dock, gt_sm, gt_wd;
static int ui_light = 1;
#define C_ACC    acc_c
#define C_ACC_D  acc_d
#define C_ACC_L  acc_l

static u32 acc_c = 0xB48CFF, acc_d = 0x5A34B8, acc_l = 0x2A1E4E;
enum { APP_TERM, APP_CALC, APP_NOTE, APP_ABOUT, APP_PAINT, APP_MINES, APP_SNAKE,
       APP_TTT, APP_CLOCK, APP_FILES, APP_TASKS, APP_CAL, APP_SET, APP_WEB, APP_PIANO, APP_2048, APP_CRAFT, APP_MEM, APP_PONG, APP_MAZE, APP_AI, APP_TETRIS, APP_BREAK, APP_FLAP, APP_TIMER, APP_MON, APP_COUNT };

typedef struct { u16 cell[TROWS][TCOLS]; int cx, cy; u32 fg; u16 line[LINEMAX]; int len; u16 hist[8][LINEMAX]; int hlen[8], hn, hpos; } TermSt;
typedef struct { int acc, cur, op, fresh, err; } CalcSt;
typedef struct { u16 text[NOTE_MAX]; int len, pos, fid, msg; u32 msg_until; u16 q[24]; int qlen, finding; } NoteSt;
typedef struct { u8 mine[81], st[81], cnt[81]; int state, placed, flags; u32 t0, t_end; } MineSt;
typedef struct { u8 x[300], y[300]; int len, dir, ndir, fx, fy, score, alive, paused; u32 last; } SnakeSt;
typedef struct { u8 b[9]; int over, w, d, l, status; } TttSt;
typedef struct { int sel, last_row; u32 last_ms; } ListSt;
typedef struct { int page, scroll, fid, hist[8], hn, content_h; } WebSt;
typedef struct { int dummy; } PianoSt;
typedef struct { u16 b[16]; int score, over; } G48;
#define CW 32
#define CD 32
#define CH 12
static u8 cr_world[CW * CD * CH];
typedef struct { int px, py, pz, vz, yaw, pitch, mvf, mvs, ground, inv[9], sel, mined; u32 mvt, last; } CraftSt;
typedef struct { u8 c[16], st[16]; int first, moves, done, lock; u32 until; } MemSt;
typedef struct { int bx, by, vx, vy, py, ay, sc, sa, over; u32 last; } PongSt;
typedef struct { int a[40]; u8 b[256]; u32 u[8]; u32 last; int over, score, best; } GmSt;
static void tt_new(GmSt *g); static void bk_new(GmSt *g); static void fl_new(GmSt *g); static void tm_new(GmSt *g);
static void button(int x, int y, int w, int h, const char *l, int on, int primary);
typedef struct { int px, py, ang, gems, total, won, open; u32 t0, tend; int gx[12], gy[12], ga[12]; } MazeSt;
static void g48_new(G48 *g);
static void craft_new(CraftSt *c);
static void mem_new(MemSt *m);
static void pong_new(PongSt *g);
static void maze_new(MazeSt *m);

typedef struct {
    int used, type, x, y, w, h, min, max, rx, ry, rw, rh; u32 t0;
    const char *title;
    char tbuf[48];
    union { TermSt t; CalcSt c; NoteSt n; MineSt m; SnakeSt s; TttSt g; ListSt l; WebSt web; PianoSt pn; G48 g48; CraftSt cr; MemSt mem; PongSt pg; MazeSt mz; GmSt gm; } u;
} Win;

typedef struct { char name[24]; int used, len; u16 text[FSIZE]; } File;

/* ================= состояние ================= */
static u32 *gfx, *wall, *tmpb;
static int clx0, cly0, clx1 = SW, cly1 = SH;

#ifdef HOST
static Win wins[MAXW];
#else
#define wins ((Win *)0xA50000)
#endif
static int zo[MAXW], nz;               /* порядок окон: снизу вверх */
static int mx = SW / 2, my = SH / 2, mbtn;
static int drag_win = -1, drag_dx, drag_dy;
static int menu_open;                  /* меню «Пуск» */
static u16 sq[24]; static int sqlen;   /* строка поиска */
static int sm_hover = -1;
static int dd, dd_hover = -1;          /* выпадающее меню: 0 нет, 1 системное, 2 «Окно» */
static int dock_hover = -1;
static int icon_sel = -1;
static int lang;                       /* 0 - EN, 1 - RU */
static int mods, caps;                 /* mods: 1 lshift, 2 rshift, 4 ctrl, 8 alt */
static int dirty = 1, exit_req;
static u32 now_ms, last_clock_ms, last_click_ms, last_sec;
static int last_click_icon = -1, blink;
static int clk_h, clk_m, clk_s, clk_d = 1, clk_mo = 1, clk_y = 2026;
static u32 rng = 2463534242u;
static int exit_pend, snd_on = 1; static u32 exit_t;
static void snd_play(int id);
static void request_exit(int n) { if (exit_pend) return; exit_pend = n; exit_t = now_ms + 900; snd_play(4); }

#define NUSERS 4
typedef struct { char name[16]; u32 hash; int used; } User;
typedef struct { File f[NFILES]; User u[NUSERS]; u8 pad[512]; } FsX;
#ifdef HOST
static FsX fsx;
#else
#define fsx (*(FsX *)0xA40000)
#endif
#define fs (fsx.f)
#define users (fsx.u)
static int login = 1, cur_user = -1, sel_user = -1, pw_len, pw_err, welcomed; static char pw_in[24];
static u32 pw_hash(const char *s) {
    if (!*s) return 0;
    u32 h = 2166136261u ^ 0x4C535450u;
    for (; *s; s++) { h ^= (u8)*s; h *= 16777619u; }
    return h ? h : 1;
}
static const char *cur_name(void) { return cur_user >= 0 && users[cur_user].used ? users[cur_user].name : "Guest"; }
static int user_find(const char *n) { for (int i = 0; i < NUSERS; i++) if (users[i].used) { const char *a = users[i].name, *b = n; while (*a && *a == *b) { a++; b++; } if (!*a && !*b) return i; } return -1; }
static int is_admin(int u) { return u >= 0 && u == user_find("Lastep"); }
static void do_logout(void);
#ifdef HOST
static u8 cv[PW * PH], cvu[PW * PH];
#else
#define cv ((u8 *)0xA00000)               /* холст Paint — в верхней памяти */
#define cvu ((u8 *)0xA20000)
#endif
static int sw_run; static u32 sw_t0, sw_acc, last_sw;
static int p_tool, sh_x, sh_y, p_col, p_size = 1, stroke, pl_x, pl_y;

static u32 rnd(void) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }

/* ================= базовая графика ================= */
static void set_clip(int x0, int y0, int x1, int y1) {
    clx0 = x0 < 0 ? 0 : x0; cly0 = y0 < 0 ? 0 : y0;
    clx1 = x1 > SW ? SW : x1; cly1 = y1 > SH ? SH : y1;
}
static void reset_clip(void) { clx0 = 0; cly0 = 0; clx1 = SW; cly1 = SH; }

static u32 mix(u32 d, u32 s, int a) {      /* a: 0..255 - доля s */
    int ia = 255 - a;
    u32 r = ((((d >> 16) & 255) * ia + ((s >> 16) & 255) * a) / 255) << 16;
    u32 g = ((((d >> 8) & 255) * ia + ((s >> 8) & 255) * a) / 255) << 8;
    u32 b = (((d & 255) * ia + (s & 255) * a) / 255);
    return r | g | b;
}
static void set_accent(int i);
static u32 lerp(u32 a, u32 b, int i, int n) { return mix(a, b, n > 0 ? i * 255 / n : 0); }

static int accent_idx;
static void set_accent(int i) {
    static const u32 A[6] = { 0xB48CFF, 0x4CE0FF, 0xFFC21A, 0xFF5CE0, 0x3CE08A, 0x16D6D0 };
    accent_idx = i % 6; acc_c = A[accent_idx];
    acc_d = mix(acc_c, 0x000000, 80); acc_l = mix(c_face, acc_c, ui_light ? 40 : 70);
}
static void pxa(int x, int y, u32 c, int a) {
    if (a <= 0 || x < clx0 || x >= clx1 || y < cly0 || y >= cly1) return;
    u32 *p = &gfx[y * SW + x];
    *p = a >= 255 ? c : mix(*p, c, a);
}
static void px(int x, int y, u32 c) { pxa(x, y, c, 255); }

static void spanfill(int x0, int x1, int y, u32 c, int a) {
    if (y < cly0 || y >= cly1 || a <= 0) return;
    if (x0 < clx0) x0 = clx0;
    if (x1 > clx1) x1 = clx1;
    u32 *p = gfx + y * SW;
    if (a >= 255) for (; x0 < x1; x0++) p[x0] = c;
    else for (; x0 < x1; x0++) p[x0] = mix(p[x0], c, a);
}
static void recta(int x, int y, int w, int h, u32 c, int a) { for (int j = 0; j < h; j++) spanfill(x, x + w, y + j, c, a); }
static void rect(int x, int y, int w, int h, u32 c) { recta(x, y, w, h, c, 255); }
static void hline(int x, int y, int w, u32 c) { rect(x, y, w, 1, c); }
static void vline(int x, int y, int h, u32 c) { rect(x, y, 1, h, c); }

static void line(int x0, int y0, int x1, int y1, u32 c) {
    int dx = x1 > x0 ? x1 - x0 : x0 - x1, dy = y1 > y0 ? y0 - y1 : y1 - y0;
    int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, err = dx + dy;
    for (;;) {
        px(x0, y0, c);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

static u32 isqrt(u32 n) {
    u32 r = 0, b = 1u << 30;
    while (b > n) b >>= 2;
    while (b) { if (n >= r + b) { n -= r + b; r = (r >> 1) + b; } else r >>= 1; b >>= 2; }
    return r;
}
/* покрытие пикселя (i,j) скруглённым прямоугольником w x h с радиусом r, 0..255 */
static int rcov(int i, int j, int w, int h, int r) {
    int dx = 0, dy = 0;
    if (i < r) dx = 2 * r - 2 * i - 1; else if (i >= w - r) dx = 2 * i + 1 - 2 * (w - r);
    if (j < r) dy = 2 * r - 2 * j - 1; else if (j >= h - r) dy = 2 * j + 1 - 2 * (h - r);
    if (!dx || !dy) return 255;
    int s16 = (int)isqrt((u32)(dx * dx + dy * dy) << 8);
    int c16 = 16 * r + 8 - s16 / 2;
    if (c16 >= 16) return 255;
    if (c16 <= 0) return 0;
    return c16 * 255 / 16;
}

/* скруглённый прямоугольник с вертикальным градиентом и прозрачностью a */
static void rrect_g(int x, int y, int w, int h, int r, u32 c0, u32 c1, int a) {
    if (w <= 0 || h <= 0) return;
    if (r * 2 > w) r = w / 2;
    if (r * 2 > h) r = h / 2;
    for (int j = 0; j < h; j++) {
        int yy = y + j;
        if (yy < cly0 || yy >= cly1) continue;
        u32 c = c0 == c1 ? c0 : lerp(c0, c1, j, h > 1 ? h - 1 : 1);
        if (r == 0 || (j >= r && j < h - r)) { spanfill(x, x + w, yy, c, a); continue; }
        spanfill(x + r, x + w - r, yy, c, a);
        for (int i = 0; i < r; i++) {
            pxa(x + i, yy, c, rcov(i, j, w, h, r) * a / 255);
            pxa(x + w - 1 - i, yy, c, rcov(w - 1 - i, j, w, h, r) * a / 255);
        }
    }
}
static void rrect(int x, int y, int w, int h, int r, u32 c, int a) { rrect_g(x, y, w, h, r, c, c, a); }

/* контур в 1 пиксель */
static void rring(int x, int y, int w, int h, int r, u32 c, int a) {
    if (w <= 2 || h <= 2) return;
    if (r * 2 > w) r = w / 2;
    if (r * 2 > h) r = h / 2;
    int ri = r > 0 ? r - 1 : 0;
    for (int j = 0; j < h; j++) {
        int yy = y + j;
        if (yy < cly0 || yy >= cly1) continue;
        int edge = j == 0 || j == h - 1, corner = j <= r + 1 || j >= h - 2 - r;
        for (int i = 0; i < w; i++) {
            if (!edge) {
                if (!corner && i > 0 && i < w - 1) { i = w - 2; continue; }
                if (corner && i >= r + 2 && i < w - r - 2) { i = w - r - 3; continue; }
            }
            int co = rcov(i, j, w, h, r);
            int ci = (i >= 1 && i < w - 1 && j >= 1 && j < h - 1) ? rcov(i - 1, j - 1, w - 2, h - 2, ri) : 0;
            int al = co - ci;
            if (al > 0) pxa(x + i, yy, c, al * a / 255);
        }
    }
}

static void disc(int cx, int cy, int r, u32 c, int a) { rrect(cx - r, cy - r, 2 * r, 2 * r, r, c, a); }

static void tline(int x0, int y0, int x1, int y1, int w, u32 c) {   /* линия толщиной w */
    int rr = (w + 1) / 2; if (rr < 1) rr = 1;
    int dx = x1 > x0 ? x1 - x0 : x0 - x1, dy = y1 > y0 ? y0 - y1 : y1 - y0;
    int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, err = dx + dy;
    for (;;) {
        disc(x0, y0, rr, c, 255);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

/* мягкая тень окна: кольца с убывающей прозрачностью */
static void shadow(int x, int y, int w, int h, int r, int strong) {
    static const u8 sa[9] = { 38, 31, 25, 20, 15, 11, 8, 5, 3 };
    for (int k = 1; k <= 9; k++) {
        int a = sa[k - 1] * (strong ? 18 : 9) / 10; if (a > 255) a = 255;
        rring(x - k * 2, y - k * 2 + 12, w + 4 * k, h + 4 * k, r + 2 * k, 0x05000F, a);
    }
}

/* размытие области tmpb (w*h): блочный фильтр, 2 прохода */
static u32 lbuf[SW];
static void blur_line(u32 *p, int n, int stride, int rad) {
    for (int i = 0; i < n; i++) lbuf[i] = p[i * stride];
    int sr = 0, sg = 0, sb = 0, cnt = 2 * rad + 1, inv = 65536 / cnt;
    for (int k = -rad; k <= rad; k++) {
        u32 c = lbuf[k < 0 ? 0 : k >= n ? n - 1 : k];
        sr += (c >> 16) & 255; sg += (c >> 8) & 255; sb += c & 255;
    }
    for (int i = 0; i < n; i++) {
        p[i * stride] = (u32)(((sr * inv) >> 16) << 16 | ((sg * inv) >> 16) << 8 | ((sb * inv) >> 16));
        u32 co = lbuf[i - rad < 0 ? 0 : i - rad], ca = lbuf[i + rad + 1 >= n ? n - 1 : i + rad + 1];
        sr += ((ca >> 16) & 255) - ((co >> 16) & 255);
        sg += ((ca >> 8) & 255) - ((co >> 8) & 255);
        sb += (ca & 255) - (co & 255);
    }
}
/* «стекло»: размытый фон + цветная вуаль, со скруглением r */
static void glass_gen(int x, int y, int w, int h, int r, int toponly, u32 tint, int ta, int rad) {
    int x0 = x, y0 = y, w0 = w, h0 = h;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > SW) w = SW - x;
    if (y + h > SH) h = SH - y;
    if (w <= 0 || h <= 0 || !tmpb) return;
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) tmpb[j * w + i] = gfx[(y + j) * SW + x + i];
    for (int pass = 0; pass < 2; pass++) {
        for (int j = 0; j < h; j++) blur_line(tmpb + j * w, w, 1, rad);
        for (int i = 0; i < w; i++) blur_line(tmpb + i, h, w, rad);
    }
    if (r * 2 > w) r = w / 2;
    if (r * 2 > h) r = h / 2;
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) {
        int cov = r ? ((toponly && j >= r) ? 255 : rcov(i, j, w, h, r)) : 255;
        if (!cov) continue;
        u32 c = tmpb[j * w + i];
        /* лёгкое насыщение размытого фона, как у Liquid Glass */
        int cr = (c >> 16) & 255, cg = (c >> 8) & 255, cb = c & 255, lum = (cr * 3 + cg * 6 + cb) / 10;
        cr += (cr - lum) / 3; cg += (cg - lum) / 3; cb += (cb - lum) / 3;
        cr = cr < 0 ? 0 : cr > 255 ? 255 : cr; cg = cg < 0 ? 0 : cg > 255 ? 255 : cg; cb = cb < 0 ? 0 : cb > 255 ? 255 : cb;
        u32 b = mix((u32)(cr << 16 | cg << 8 | cb), tint, ta);
        u32 *d = &gfx[(y + j) * SW + x + i];
        *d = cov >= 255 ? b : mix(*d, b, cov);
    }
    /* блик сверху и яркая кромка */
    int hl = h0 / 3 < 20 ? h0 / 3 : 20;
    for (int j = 1; j <= hl; j++) spanfill(x0 + r, x0 + w0 - r, y0 + j, 0xFFFFFF, 50 * (hl - j) / hl);
    if (toponly) { spanfill(x0 + r, x0 + w0 - r, y0, 0xFFFFFF, 170); }
    else {
        rring(x0, y0, w0, h0, r, 0xFFFFFF, 160);
        if (w0 > 4 && h0 > 4) rring(x0 + 1, y0 + 1, w0 - 2, h0 - 2, r > 0 ? r - 1 : 0, 0xFFFFFF, 36);
        for (int j = 1; j <= hl / 2; j++) spanfill(x0 + r, x0 + w0 - r, y0 + h0 - 1 - j, 0x000000, 22 * (hl / 2 - j) / (hl / 2 + 1));
    }
}
static void glass(int x, int y, int w, int h, int r, u32 tint, int ta, int rad) { glass_gen(x, y, w, h, r, 0, tint, ta, rad); }

/* ================= обои ================= */
static int wall_theme;
static int wall_idx = 0;
static void make_wall(void);
static void set_theme(int light) {
    ui_light = light;
    if (light) {
        c_face = 0xEDF8FD; c_title = 0xD8EEF9; c_titlei = 0xC6E2F2; c_sep = 0xB4D6EA; c_btn = 0xD6ECF8; c_btnd = 0xBFDDEF; c_border = 0x7DB4D4;
        c_field = 0xFFFFFF; c_text = 0x10304A; c_dim = 0x5A7E96;
        gt_bar = 0xEAF7FF; gt_dd = 0xF0FAFF; gt_dock = 0xE6F5FF; gt_sm = 0xF0FAFF; gt_wd = 0xFFFFFF;
    } else {
        c_face = 0x24195A; c_title = 0x3A2A8C; c_titlei = 0x2C2070; c_sep = 0x5A46B8; c_btn = 0x44329A; c_btnd = 0x30237A; c_border = 0x9A7CFF;
        c_field = 0x180F42; c_text = 0xFFFFFF; c_dim = 0xC4B8FF;
        gt_bar = 0x1C1248; gt_dd = 0x28196A; gt_dock = 0x241660; gt_sm = 0x28196A; gt_wd = 0x382A8A;
    }
    acc_d = mix(acc_c, 0x000000, 80); acc_l = mix(c_face, acc_c, light ? 40 : 70);
    make_wall();
}
static void make_wall(void) {
    typedef struct { int cx, cy, r; u32 col; int k; } WB_;
    static const WB_ BSET[4][7] = {
      { { 610, 140, 400, 0x1FC8A0, 225 }, { 130, 400, 440, 0xFF6B4A, 205 }, { 420, 320, 320, 0x35A8F0, 185 },
        { 720, 540, 280, 0xFFC247, 170 }, { 60, 40, 260, 0x7C5CFF, 130 }, { 300, 80, 200, 0xFF5C9A, 90 }, { 560, 420, 180, 0x1FC8A0, 110 } },
      { { 600, 500, 420, 0xFF7A3C, 230 }, { 200, 150, 380, 0xFF3C8E, 210 }, { 420, 300, 300, 0xFFC24A, 170 },
        { 720, 120, 260, 0x8A3CFF, 160 }, { 80, 520, 240, 0xFF5A5A, 150 }, { 400, 560, 200, 0xFFE08A, 120 }, { 760, 400, 180, 0xB43CFF, 100 } },
      { { 400, 500, 460, 0x1AA0FF, 230 }, { 100, 100, 380, 0x20E0D0, 200 }, { 700, 200, 300, 0x2C58FF, 190 },
        { 300, 250, 260, 0x7AF0FF, 130 }, { 760, 560, 260, 0x0A6AFF, 170 }, { 60, 520, 220, 0x40FFC0, 120 }, { 520, 60, 200, 0x9AD0FF, 100 } },
      { { 400, 300, 420, 0x6A7090, 170 }, { 100, 100, 300, 0x4A506A, 160 }, { 700, 500, 320, 0x5A6080, 160 },
        { 650, 100, 240, 0x8A90B0, 110 }, { 150, 500, 260, 0x3A4060, 160 }, { 400, 100, 200, 0x7A80A0, 90 }, { 760, 300, 180, 0x606890, 110 } } };
    static const u32 WBASE[4][4] = { { 0xFFF1DC, 0xFFDCE4, 0x051318, 0x0D2A2C }, { 0xFFE6D6, 0xFFD0E8, 0x2A0A28, 0x4A1530 },
                                     { 0xD6F4FF, 0xE6FFF6, 0x04182C, 0x083A50 }, { 0xE8EAF0, 0xF4F4F8, 0x0C0D14, 0x1A1C28 } };
    if (!ui_light && (wall_idx & 3) == 0) {      /* яркие неоновые сумерки: луна над горами и водой */
        for (int y = 0; y < SH; y++) for (int x = 0; x < SW; x++) {
            int H = 400;
            u32 base = y < H ? (y < 200 ? lerp(0x3A1A9A, 0x8A2CC8, y, 200) : lerp(0x8A2CC8, 0xFF6AC8, y - 200, 200)) : lerp(0x5A1CA8, 0x1A0A5A, y - H, SH - H);
            int r = (base >> 16) & 255, g = (base >> 8) & 255, b = base & 255;
            int dx = x - 530, dy = y - 230, d2 = dx * dx + dy * dy;
            int R2 = 330 * 330; if (d2 < R2) { int w = (R2 - d2) * 256 / R2; w = w * w >> 8; r += 120 * w >> 8; g += 120 * w >> 8; b += 150 * w >> 8; }
            int c2 = 70 * 70; if (d2 < c2) { int w = (c2 - d2) * 256 / c2; w = w > 100 ? 256 : w * 2 + 56; if (w > 256) w = 256; r += (255 - r) * w >> 8; g += (250 - g) * w >> 8; b += (255 - b) * w >> 8; }
            if (y < 300) { u32 q = ((u32)x * 2654435761u) ^ ((u32)y * 2246822519u); if ((q >> 24) < 2) { int tw_ = 120 + (int)((q >> 16) & 127); r += tw_ >> 1; g += tw_ >> 1; b += tw_; } }
            int tri = (x * 3 / 2) % 240; tri = tri < 120 ? tri : 240 - tri;
            int ridge1 = 372 - tri / 3 - (x > 300 ? (x - 300) / 14 : 0) + (x < 200 ? (200 - x) / 3 : 0);
            int tri2 = (x * 5 / 3 + 90) % 180; tri2 = tri2 < 90 ? tri2 : 180 - tri2;
            int ridge2 = 400 - tri2 / 3 - (x < 260 ? (260 - x) / 2 : 0) - (x > 620 ? (x - 620) / 2 : 0);
            if (y >= ridge1 && y < H) { int k = (y - ridge1) * 255 / 60; if (k > 255) k = 255; r = r * 90 >> 8; g = g * 60 >> 8; b = lerp(0x5A2AB0, 0x2A1070, k, 255) & 255; r = (lerp(0x7A2AB8, 0x2A0A70, k, 255) >> 16) & 255; g = (lerp(0x3A1A8C, 0x14084A, k, 255) >> 8) & 255; }
            if (y >= ridge2 && y < H + 6) { r = 0x18; g = 0x0A; b = 0x48; if (y == ridge2) { r = 0xC0; g = 0x70; b = 0xFF; } }
            if (y >= H) { int rx = x - 530, ry = y - H; int sh = ((ry * ry / 7 + ry * 3) % 31) < 3; int rd = rx * rx / 2 + ry * ry * 12; if (rd < 330 * 330 / 1) { int w = (330 * 330 - rd) * 200 / (330 * 330); r += 120 * w >> 8; g += 110 * w >> 8; b += 170 * w >> 8; }
                if (sh) { r += 30; g += 20; b += 50; } }
            int vx = x - 400, vy = y - 300, v = (vx * vx + vy * vy) >> 11; if (v > 110) v = 110; r = r * (256 - v) >> 8; g = g * (256 - v) >> 8; b = b * (256 - v) >> 8;
            int n = (int)(((u32)x * 2654435761u + (u32)y * 40503u) >> 29) - 3; r += n; g += n; b += n;
            if (wall_theme == 1) { int q = r; r = b; b = q; } else if (wall_theme == 2) { int q = r; r = g; g = b; b = q; }
            r = r < 0 ? 0 : r > 255 ? 255 : r; g = g < 0 ? 0 : g > 255 ? 255 : g; b = b < 0 ? 0 : b > 255 ? 255 : b;
            wall[y * SW + x] = (u32)(r << 16 | g << 8 | b);
        }
        return;
    }
    const WB_ *B = BSET[wall_idx & 3]; const u32 *WBS = WBASE[wall_idx & 3];
    for (int y = 0; y < SH; y++) for (int x = 0; x < SW; x++) {
        int t = (y * 200 + x * 56) / SH; if (t > 255) t = 255;
        u32 base = ui_light ? lerp(WBS[0], WBS[1], t, 255) : lerp(WBS[2], WBS[3], t, 255);
        int r = (base >> 16) & 255, g = (base >> 8) & 255, b = base & 255;
        for (int k = 0; k < 7; k++) {
            int dx = x - B[k].cx, dy = y - B[k].cy, d2 = dx * dx + dy * dy, r2 = B[k].r * B[k].r;
            if (d2 >= r2) continue;
            int w = (r2 - d2) * 256 / r2; w = w * w >> 8; w = w * B[k].k >> 8;
            if (ui_light) { int a = w * 120 >> 8; r += (int)(((int)((B[k].col >> 16) & 255) - r) * a >> 8); g += (int)(((int)((B[k].col >> 8) & 255) - g) * a >> 8); b += (int)(((int)(B[k].col & 255) - b) * a >> 8); }
            else { r += (int)(((B[k].col >> 16) & 255) * w >> 8); g += (int)(((B[k].col >> 8) & 255) * w >> 8); b += (int)((B[k].col & 255) * w >> 8); }
        }
        int n = (int)(((u32)x * 2654435761u + (u32)y * 40503u) >> 29) - 3;     /* лёгкий дизеринг */
        if (!ui_light) { r = r * 7 / 10; g = g * 7 / 10; b = b * 8 / 10; }
        if (!ui_light && (x % 40 == 0 || y % 40 == 0)) { r += 9; g += 13; b += 26; }
        if (!ui_light) { int vx = x - SW / 2, vy = y - SH / 2, v = (vx * vx + vy * vy) >> 11; if (v > 90) v = 90; r = r * (256 - v) >> 8; g = g * (256 - v) >> 8; b = b * (256 - v) >> 8; }
        r += n; g += n; b += n;
        if (wall_theme == 1) { int q = r; r = b; b = q; } else if (wall_theme == 2) { int q = r; r = g; g = b; b = q; }
        else if (wall_theme == 3) { int q = (r + g + b) / 3; r = q * 8 / 10; g = q * 9 / 10; b = q * 12 / 10; }
        r = r < 0 ? 0 : r > 255 ? 255 : r; g = g < 0 ? 0 : g > 255 ? 255 : g; b = b < 0 ? 0 : b > 255 ? 255 : b;
        wall[y * SW + x] = (u32)(r << 16 | g << 8 | b);
    }
    /* пузыри Frutiger Aero */
    static const int BB[][3] = { {90,480,46},{150,540,24},{60,380,16},{700,90,38},{760,160,18},{640,500,52},{720,420,22},{380,560,30},{300,120,20},{520,90,14},{200,250,12},{430,470,16} };
    for (unsigned q = 0; q < sizeof BB / sizeof BB[0]; q++) {
        int cx = BB[q][0], cy = BB[q][1], R = BB[q][2];
        for (int y = cy - R; y <= cy + R; y++) for (int x = cx - R; x <= cx + R; x++) {
            if (x < 0 || y < 0 || x >= SW || y >= SH) continue;
            int dx = x - cx, dy = y - cy, d2 = dx * dx + dy * dy; if (d2 > R * R) continue;
            int a = 10 + d2 * 40 / (R * R); if (d2 > (R - 2) * (R - 2)) a = 120;
            int hx = dx + R / 3, hy = dy + R / 3; if (hx * hx + hy * hy < R * R / 14) a = 150;
            if (dy > 0 && dy > R / 2 && dx < 0) a += 14;
            u32 d = wall[y * SW + x]; wall[y * SW + x] = mix(d, ui_light ? 0xFFFFFF : 0x9AE6FF, a);
        }
    }
}

/* ================= текст (UTF-8, сглаженные шрифты) ================= */
typedef struct { const GInfo *g; const u8 *d; int asc; } Font;
static const Font F_UI   = { font_ui,   font_ui_data,   12 };
static const Font F_BOLD = { font_bold, font_bold_data, 12 };
static const Font F_MONO = { font_mono, font_mono_data, 12 };
static const Font F_BIG  = { font_big,  font_big_data,  24 };

/* ---- язык системы: 0 RU, 1 EN, 2 ES, 3 DE, 4 FR. Перевод по тексту: русская фраза -> таблица I18N ---- */
static int ui_lang = 1;     /* по умолчанию английский */
static const char *const LANG_NAME[5] = { "Русский", "English", "Español", "Deutsch", "Français" };
static int tr_eq(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
static const char *tr(const char *s) {
    if (!ui_lang || !s) return s;
    for (int i = 0; i < (int)(sizeof(I18N) / sizeof(I18N[0])); i++) {
        const char *k = I18N[i].k;
        if (k[0] == s[0] && k[1] == s[1] && tr_eq(k, s)) return I18N[i].v[ui_lang - 1];
    }
    return s;
}
static int gidx(u16 cp) {
    if (cp >= 0xC0 && cp <= 0xFF && cp != 0xD7 && cp != 0xF7) return FONT_BASIC + 10 + 2 + (cp - 0xC0) - (cp > 0xD7) - (cp > 0xF7);
    if (cp == 0xA1) return FONT_BASIC + 10;
    if (cp == 0xBF) return FONT_BASIC + 11;
    if (cp >= 0x20 && cp < 0x7F) return cp - 0x20;
    if (cp >= 0x410 && cp <= 0x44F) return 95 + cp - 0x410;
    if (cp == 0x401) return 159;
    if (cp == 0x451) return 160;
    if (cp == 0x2116) return 161;
    for (int i = 0; i < (int)(sizeof(font_extra) / sizeof(font_extra[0])); i++) if (font_extra[i] == cp) return FONT_BASIC + i;
    return '?' - 0x20;
}
static int gdraw(const Font *f, int x, int y, u16 cp, u32 fg) {
    const GInfo *g = &f->g[gidx(cp)];
    if (g->w) {
        int gx = x + g->xoff, gy = y + f->asc + g->yoff;
        const u8 *d = f->d + g->off;
        for (int r = 0; r < g->h; r++) {
            int yy = gy + r;
            if (yy < cly0 || yy >= cly1) continue;
            for (int c = 0; c < g->w; c++) {
                int k = r * g->w + c, a = (k & 1) ? (d[k >> 1] & 15) : (d[k >> 1] >> 4);
                if (a) pxa(gx + c, yy, fg, a * 17);
            }
        }
    }
    return g->adv;
}

static const char *u8next(const char *s, u16 *cp) {
    u8 c = (u8)s[0];
    if (c < 0x80) { *cp = c; return s + 1; }
    if ((c & 0xE0) == 0xC0 && s[1]) { *cp = (u16)(((c & 0x1F) << 6) | (s[1] & 0x3F)); return s + 2; }
    if ((c & 0xF0) == 0xE0 && s[1] && s[2]) { *cp = (u16)(((c & 0x0F) << 12) | ((s[1] & 0x3F) << 6) | (s[2] & 0x3F)); return s + 3; }
    *cp = '?'; return s + 1;
}
static int u8enc(u16 c, char *o) {
    if (c < 0x80) { o[0] = (char)c; return 1; }
    if (c < 0x800) { o[0] = (char)(0xC0 | (c >> 6)); o[1] = (char)(0x80 | (c & 0x3F)); return 2; }
    o[0] = (char)(0xE0 | (c >> 12)); o[1] = (char)(0x80 | ((c >> 6) & 0x3F)); o[2] = (char)(0x80 | (c & 0x3F)); return 3;
}

static void text_f(const Font *f, int x, int y, const char *s, u32 fg) {
    u16 c; s = tr(s);
    while (*s) { s = u8next(s, &c); x += gdraw(f, x, y, c, fg); }
}
static int tw_f(const Font *f, const char *s) {
    int n = 0; u16 c; s = tr(s);
    while (*s) { s = u8next(s, &c); n += f->g[gidx(c)].adv; }
    return n;
}
static void text(int x, int y, const char *s, u32 fg)  { text_f(&F_UI, x, y, s, fg); }
static void textb(int x, int y, const char *s, u32 fg) { text_f(&F_BOLD, x, y, s, fg); }
static void textbig(int x, int y, const char *s, u32 fg) { text_f(&F_BIG, x, y, s, fg); }
static int tw(const char *s)  { return tw_f(&F_UI, s); }
static int twb(const char *s) { return tw_f(&F_BOLD, s); }
static int twbig(const char *s) { return tw_f(&F_BIG, s); }
static void text_c(int x, int y, int w, const char *s, u32 fg)  { text(x + (w - tw(s)) / 2, y, s, fg); }
static void textb_c(int x, int y, int w, const char *s, u32 fg) { textb(x + (w - twb(s)) / 2, y, s, fg); }
static void text_r(int xr, int y, const char *s, u32 fg) { text(xr - tw(s), y, s, fg); }
static void glyph(int x, int y, u16 cp, u32 fg) { if (cp > 0x20) gdraw(&F_MONO, x, y, cp, fg); }

static int str_eq(const char *a, const char *b) {
    while (*a && *a == *b) { a++; b++; }
    return *a == *b;
}
static void str_cpy(char *d, const char *s, int max) {
    int i = 0;
    while (s[i] && i < max - 1) { d[i] = s[i]; i++; }
    d[i] = 0;
}
static int itoa_(int v, char *o) {
    char t[12]; int n = 0, k = 0;
    u32 u = v < 0 ? 0u - (u32)v : (u32)v;
    if (v < 0) o[k++] = '-';
    do { t[n++] = (char)('0' + u % 10); u /= 10; } while (u);
    while (n) o[k++] = t[--n];
    o[k] = 0;
    return k;
}
static int arith(int a, int op, int b, int *err) {
    switch (op) {
    case '+': return (int)((u32)a + (u32)b);
    case '-': return (int)((u32)a - (u32)b);
    case '*': return (int)((u32)a * (u32)b);
    case '/': if (b == 0) { *err = 1; return 0; }
              if (b == -1) return (int)(0u - (u32)a);
              return a / b;
    }
    return b;
}

/* ================= мини-файловая система в ОЗУ ================= */
static int fs_find(const char *n) {
    for (int i = 0; i < NFILES; i++) if (fs[i].used && str_eq(fs[i].name, n)) return i;
    return -1;
}
static int fs_create(const char *n) {
    int f = fs_find(n);
    if (f >= 0) { fs[f].len = 0; return f; }
    for (int i = 0; i < NFILES; i++) if (!fs[i].used) { fs[i].used = 1; fs[i].len = 0; str_cpy(fs[i].name, n, 24); return i; }
    return -1;
}
static void fs_set_utf8(int i, const char *s) {
    u16 c; int k = 0;
    while (*s && k < FSIZE - 1) { s = u8next(s, &c); fs[i].text[k++] = c; }
    fs[i].len = k;
}
static int fs_count(void) { int n = 0; for (int i = 0; i < NFILES; i++) n += fs[i].used; return n; }
static void fs_new_name(char *o) {
    for (int k = 1; k < 100; k++) {
        char *p = o; *p++ = 'd'; *p++ = 'o'; *p++ = 'c'; p += itoa_(k, p);
        *p++ = '.'; *p++ = 't'; *p++ = 'x'; *p++ = 't'; *p = 0;
        if (fs_find(o) < 0) return;
    }
}
static int fs_nth(int n) {              /* n-й существующий файл -> индекс или -1 */
    for (int i = 0; i < NFILES; i++) if (fs[i].used && n-- == 0) return i;
    return -1;
}
static int disk_on; static u32 fs_sum_saved;
static u32 fs_sum(void) {
    const u8 *p = (const u8 *)&fsx; u32 a = 1, b = 0;
    for (unsigned i = 0; i < sizeof(fsx); i++) { a = (a + p[i]) % 65521; b = (b + a) % 65521; }
    return (b << 16) | a;
}
#define FS_SECT ((int)((sizeof(fsx) - 512 + 511) / 512))
static void fs_add_builtin(void) {
    if (fs_find("index.html") < 0) { int f = fs_create("index.html"); if (f >= 0) fs_set_utf8(f,
        "<h1>LastepOS 1.0</h1><p>Это локальная копия сайта проекта, прямо внутри системы. Страницы можно листать кнопками или стрелками.</p>"
        "<h2>Разделы</h2><ul><li><a href=\"#home\">Главная</a></li><li><a href=\"#apps\">Приложения</a></li><li><a href=\"#term\">Команды и клавиши</a></li>"
        "<li><a href=\"#run\">Запуск и диск</a></li><li><a href=\"#tech\">Как устроена система</a></li></ul>"
        "<p>Свои страницы: сохраните .html в Блокноте (до 2000 символов) и откройте в Проводнике. Теги: h1 h2 p ul li b a br hr.</p>"); }
    for (int k = 0; k < NBUILTIN; k++) {
        if (fs_find(builtin_exes[k].name) >= 0) continue;
        int f = fs_create(builtin_exes[k].name);
        if (f < 0) continue;
        for (unsigned q = 0; q < builtin_exes[k].len; q++) fs[f].text[q] = builtin_exes[k].data[q];
        fs[f].len = (int)builtin_exes[k].len;
    }
}
void gui_flush(void) {
    if (!disk_on) return;
    u32 sm = fs_sum();
    if (sm == fs_sum_saved) return;
    static u8 hdr[512];
    for (int i = 0; i < 512; i++) hdr[i] = 0;
    hdr[0] = 'L'; hdr[1] = 'S'; hdr[2] = 'F'; hdr[3] = 'S'; hdr[4] = 2;
    if (plat_disk_write(1, &fsx, FS_SECT) && plat_disk_write(0, hdr, 1)) fs_sum_saved = sm;
}
static void fs_init(void) {
    disk_on = plat_disk_ok();
    int loaded = 0;
    if (disk_on) {
        static u8 hdr[512];
        if (plat_disk_read(0, hdr, 1) && hdr[0] == 'L' && hdr[1] == 'S' && hdr[2] == 'F' && hdr[3] == 'S' && hdr[4] == 2)
            loaded = plat_disk_read(1, &fsx, FS_SECT);
    }
    if (!loaded) {
        for (unsigned i = 0; i < sizeof(fsx); i++) ((u8 *)&fsx)[i] = 0;
        str_cpy(users[0].name, "Guest", 16); users[0].used = 1; users[0].hash = 0;
        str_cpy(users[1].name, "Lastep", 16); users[1].used = 1; users[1].hash = pw_hash("lastep");
        int f = fs_create("readme.txt");
        fs_set_utf8(f, "Добро пожаловать в LastepOS!\n\nФайлы сохраняются на диск (если он подключён) и живут после перезагрузки.\n"
                       "Откройте файл двойным кликом в Проводнике, измените и сохраните (Ctrl+S).\n"
                       "Программы .exe запускаются в терминале: hello.exe, primes.exe, dice.exe.");
        f = fs_create("hello.txt");
        fs_set_utf8(f, "Привет, мир!");
    }
    { int any = 0; for (int i = 0; i < NUSERS; i++) any |= users[i].used; if (!any) { str_cpy(users[0].name, "Guest", 16); users[0].used = 1; users[0].hash = 0; } }
    fs_add_builtin();
    fs_sum_saved = loaded ? fs_sum() : 0;
}

/* ================= приложения ================= */
static const u32 vga_pal[16] = {
    0x000000, 0x0000AA, 0x00AA00, 0x00AAAA, 0xAA0000, 0xAA00AA, 0xAA5500, 0xAAAAAA,
    0x555555, 0x5555FF, 0x55FF55, 0x55FFFF, 0xFF5555, 0xFF55FF, 0xFFFF55, 0xFFFFFF
};
static const short sin60[60] = {
    0,105,208,309,407,500,588,669,743,809,866,914,951,978,995,1000,995,978,951,914,866,809,743,669,588,500,407,309,208,105,
    0,-105,-208,-309,-407,-500,-588,-669,-743,-809,-866,-914,-951,-978,-995,-1000,-995,-978,-951,-914,-866,-809,-743,-669,-588,-500,-407,-309,-208,-105
};

static int open_app(int type);
static void warn(const char *t);
static void notify(const char *t);
static void set_wall(int i);
static int calc_str(const char *s, long *out);
static void fmt_long(long v, char *o);
static void pet_ev(int cat, int ms);
static int rec_app[6], rec_n;
static void rec_push(int t) { if (t == APP_ABOUT) return; int j = 0; for (int i = 0; i < rec_n; i++) if (rec_app[i] != t) rec_app[j++] = rec_app[i]; if (j > 5) j = 5; for (int i = j; i > 0; i--) rec_app[i] = rec_app[i - 1]; rec_app[0] = t; rec_n = j + 1 > 6 ? 6 : j + 1; }
static void ai_open(void);
static u32 sm_t0, fade_t0, bounce_t0; static int bounce_type = -1;
static int open_web_file(int fid);
static void close_win(int i);
static void set_title(Win *w, const char *a, const char *b);

/* ---- терминал ---- */
static void term_clear(TermSt *t) {
    for (int r = 0; r < TROWS; r++) for (int c = 0; c < TCOLS; c++) t->cell[r][c] = ' ';
    t->cx = t->cy = 0;
}
static void term_scroll(TermSt *t) {
    for (int r = 0; r < TROWS - 1; r++) for (int c = 0; c < TCOLS; c++) t->cell[r][c] = t->cell[r + 1][c];
    for (int c = 0; c < TCOLS; c++) t->cell[TROWS - 1][c] = ' ';
    t->cy = TROWS - 1;
}
static void term_putc(TermSt *t, u16 c) {
    if (c == '\n') { t->cx = 0; t->cy++; }
    else if (c == '\b') {
        if (t->cx > 0) t->cx--;
        else if (t->cy > 0) { t->cy--; t->cx = TCOLS - 1; }
        t->cell[t->cy][t->cx] = ' ';
    } else { t->cell[t->cy][t->cx] = c; t->cx++; }
    if (t->cx >= TCOLS) { t->cx = 0; t->cy++; }
    if (t->cy >= TROWS) term_scroll(t);
}
static void term_puts(TermSt *t, const char *s) {
    u16 c; s = tr(s);
    while (*s) { s = u8next(s, &c); term_putc(t, c); }
}
static void term_num(TermSt *t, int v) { char b[16]; itoa_(v, b); term_puts(t, b); }
static void term_2d(TermSt *t, int v) { term_putc(t, (u16)('0' + v / 10 % 10)); term_putc(t, (u16)('0' + v % 10)); }

static TermSt *cur_term;
static void ex_puts(const char *u) { term_puts(cur_term, u); }
static void ex_putc(int c) { term_putc(cur_term, (u16)c); }
static void ex_num(int v) { term_num(cur_term, v); }
static unsigned ex_millis(void) { return now_ms; }
static int ex_rand(void) { return (int)(rnd() >> 1); }
typedef struct { void (*puts)(const char *); void (*putc)(int); void (*num)(int); unsigned (*millis)(void); int (*rand)(void); } ExApi;
static const ExApi EXAPI = { ex_puts, ex_putc, ex_num, ex_millis, ex_rand };
static int has_exe_ext(const char *n) { int l = 0; while (n[l]) l++; return l > 4 && n[l - 4] == '.' && n[l - 3] == 'e' && n[l - 2] == 'x' && n[l - 1] == 'e'; }
static void run_exe(TermSt *t, int f) {
    u8 *mem = plat_exec_mem();
    if (fs[f].len >= 2 && fs[f].text[0] == 'M' && fs[f].text[1] == 'Z') { term_puts(t, "Это Windows-программа (PE/MZ): ядро LastepOS не Windows и не может её выполнить.\nПоддерживается формат LEXE (см. programs/ в исходниках).\n"); return; }
    if (fs[f].len < 8 || fs[f].text[0] != 'L' || fs[f].text[1] != 'E' || fs[f].text[2] != 'X' || fs[f].text[3] != 'E') { term_puts(t, "неизвестный формат .exe (нужен LEXE)\n"); return; }
    if (!mem) { term_puts(t, "запуск программ недоступен на этой платформе\n"); return; }
    for (int i = 0; i < fs[f].len; i++) mem[i] = (u8)fs[f].text[i];
    cur_term = t;
    ((void (*)(const ExApi *))(mem + 4))(&EXAPI);
}
static const struct { const char *n; int t; } START_NAMES[] = {
    {"ai", APP_AI}, {"lastep", APP_AI}, {"term", APP_TERM}, {"calc", APP_CALC}, {"notepad", APP_NOTE}, {"about", APP_ABOUT}, {"paint", APP_PAINT},
    {"mines", APP_MINES}, {"snake", APP_SNAKE}, {"ttt", APP_TTT}, {"clock", APP_CLOCK}, {"files", APP_FILES}, {"tasks", APP_TASKS}, {"cal", APP_CAL}, {"settings", APP_SET}, {"web", APP_WEB}, {"piano", APP_PIANO}, {"2048", APP_2048}, {"craft", APP_CRAFT}, {"memory", APP_MEM}, {"pong", APP_PONG}, {"maze", APP_MAZE}, {"tetris", APP_TETRIS}, {"breakout", APP_BREAK}, {"flappy", APP_FLAP}, {"timer", APP_TIMER}, {"monitor", APP_MON},
};

static void term_exec(Win *w) {
    TermSt *t = &w->u.t;
    char buf[256]; int n = 0;
    for (int i = 0; i < t->len; i++) n += u8enc(t->line[i], buf + n);
    buf[n] = 0;
    if (t->len > 0) {
        int top = t->hn < 8 ? t->hn : 7;
        for (int k = top; k > 0; k--) { t->hlen[k] = t->hlen[k - 1]; for (int q = 0; q < t->hlen[k]; q++) t->hist[k][q] = t->hist[k - 1][q]; }
        for (int q = 0; q < t->len; q++) t->hist[0][q] = t->line[q];
        t->hlen[0] = t->len; if (t->hn < 8) t->hn++;
    }
    t->hpos = -1; t->len = 0;
    term_putc(t, '\n');
    char *p = buf; while (*p == ' ') p++;
    if (*p) {
        char *args = p; while (*args && *args != ' ') args++;
        if (*args) *args++ = 0;
        while (*args == ' ') args++;

        if (str_eq(p, "help") || str_eq(p, "?")) {
            term_puts(t, "Команды:\n"
                "  help          - эта справка        cls     - очистить экран\n"
                "  echo <текст>  - вывести текст      echo <текст> > файл - записать в файл\n"
                "  ls            - список файлов     cat <файл> - показать файл\n"
                "  rm <файл>     - удалить файл       calc a op b - калькулятор\n"
                "  time, date    - время и дата       uptime  - время работы\n"
                "  mem           - память             ver     - версия\n"
                "  color <1-f>   - цвет текста        exit    - закрыть окно\n"
                "  touch cp mv wc  - работа с файлами   history  - история (стрелки вверх/вниз)\n"
                "  whoami hostname neofetch theme <0-3>  grep <текст> <файл>  sh <скрипт>\n"
                "  users  useradd <имя> [пароль]  passwd [новый]  userdel <имя>  logout\n"
                "  (useradd, userdel, passwd <имя> <пароль>, sudo - только админ Lastep)\n"
                "  start ai - помощник Lastep AI\n"
                "  run <прог>.exe  - запустить программу (или просто имя.exe)\n"
                "  start <имя>   - запуск: calc notepad paint mines snake ttt\n"
                "                  clock files tasks cal settings about term\n"
                "  reboot, shutdown\n");
        } else if (str_eq(p, "cls") || str_eq(p, "clear")) term_clear(t);
        else if (str_eq(p, "echo")) {
            char *gt = args; while (*gt && *gt != '>') gt++;
            if (*gt == '>') {
                char *nm = gt + 1; while (*nm == ' ') nm++;
                char *e = gt; while (e > args && e[-1] == ' ') e--;
                *e = 0;
                if (!*nm) term_puts(t, "использование: echo <текст> > <файл>\n");
                else {
                    int f = fs_create(nm);
                    if (f < 0) term_puts(t, "нет места в файловой системе\n");
                    else { fs_set_utf8(f, args); if (fs[f].len < FSIZE - 1) fs[f].text[fs[f].len++] = '\n'; }
                }
            } else { term_puts(t, args); term_putc(t, '\n'); }
        }
        else if (str_eq(p, "ls")) {
            for (int i = 0; i < NFILES; i++) if (fs[i].used) {
                term_puts(t, "  "); term_puts(t, fs[i].name);
                { int k = 0; for (const char *q = fs[i].name; *q; q++) if (((u8)*q & 0xC0) != 0x80) k++; for (; k < 20; k++) term_putc(t, ' '); }
                term_num(t, fs[i].len); term_puts(t, " симв.\n");
            }
            term_num(t, fs_count()); term_puts(t, " из "); term_num(t, NFILES); term_puts(t, " файлов\n");
        } else if (str_eq(p, "cat")) {
            int f = fs_find(args);
            if (f < 0) term_puts(t, "файл не найден\n");
            else { for (int i = 0; i < fs[f].len; i++) term_putc(t, fs[f].text[i]); term_putc(t, '\n'); }
        } else if (str_eq(p, "rm")) {
            int f = fs_find(args);
            if (f < 0) term_puts(t, "файл не найден\n"); else { fs[f].used = 0; term_puts(t, "удалено\n"); }
        } else if (str_eq(p, "touch")) {
            if (!*args) term_puts(t, "использование: touch <файл>\n"); else if (fs_find(args) < 0 && fs_create(args) < 0) term_puts(t, "нет места\n");
        } else if (str_eq(p, "cp") || str_eq(p, "mv")) {
            char *b2 = args; while (*b2 && *b2 != ' ') b2++;
            if (*b2) { *b2++ = 0; while (*b2 == ' ') b2++; }
            int a = fs_find(args);
            if (a < 0 || !*b2) term_puts(t, "использование: cp|mv <файл> <новое_имя>\n");
            else if (fs_find(b2) >= 0) term_puts(t, "такой файл уже есть\n");
            else if (p[0] == 'm') str_cpy(fs[a].name, b2, 24);
            else { int d = fs_create(b2); if (d < 0) term_puts(t, "нет места\n"); else { for (int i = 0; i < fs[a].len; i++) fs[d].text[i] = fs[a].text[i]; fs[d].len = fs[a].len; } }
        } else if (str_eq(p, "wc")) {
            int f = fs_find(args);
            if (f < 0) term_puts(t, "файл не найден\n");
            else { int ln = 0, wd = 0, in_w = 0; for (int i = 0; i < fs[f].len; i++) { u16 c = fs[f].text[i]; if (c == '\n') ln++; if (c == ' ' || c == '\n') in_w = 0; else if (!in_w) { in_w = 1; wd++; } }
                   term_num(t, ln + 1); term_puts(t, " строк, "); term_num(t, wd); term_puts(t, " слов, "); term_num(t, fs[f].len); term_puts(t, " симв.\n"); }
        } else if (str_eq(p, "whoami")) { term_puts(t, cur_name()); term_putc(t, '\n'); }
        else if (str_eq(p, "run") || has_exe_ext(p)) {
            const char *nm = str_eq(p, "run") ? args : p; int f = fs_find(nm);
            if (f < 0) term_puts(t, "файл не найден\n"); else run_exe(t, f);
        }
        else if (str_eq(p, "grep")) {
            char *fl = args; while (*fl && *fl != ' ') fl++;
            if (*fl) { *fl++ = 0; while (*fl == ' ') fl++; }
            int f = fs_find(fl); u16 nd[24]; int nl = 0; const char *q = args; u16 cc;
            while (*q && nl < 23) { q = u8next(q, &cc); nd[nl++] = cc; }
            if (f < 0 || !nl) term_puts(t, "использование: grep <текст> <файл>\n");
            else {
                int L = fs[f].len, i = 0;
                while (i < L) {
                    int e = i; while (e < L && fs[f].text[e] != '\n') e++;
                    int hit = 0; for (int a = i; a + nl <= e && !hit; a++) { int ok = 1; for (int b = 0; b < nl; b++) if (fs[f].text[a + b] != nd[b]) { ok = 0; break; } hit = ok; }
                    if (hit) { for (int a = i; a < e; a++) term_putc(t, fs[f].text[a]); term_putc(t, '\n'); }
                    i = e + 1;
                }
            }
        }
        else if (str_eq(p, "sh")) {
            static int depth; int f = fs_find(args);
            if (f < 0) term_puts(t, "использование: sh <файл со скриптом>\n");
            else if (depth >= 2) term_puts(t, "слишком глубокая вложенность\n");
            else {
                depth++; int i = 0, L = fs[f].len;
                while (i < L) {
                    t->len = 0;
                    while (i < L && fs[f].text[i] != '\n' && t->len < LINEMAX) { t->line[t->len++] = fs[f].text[i]; term_putc(t, fs[f].text[i]); i++; }
                    while (i < L && fs[f].text[i] != '\n') i++;
                    if (i < L) i++;
                    term_exec(w);
                }
                depth--;
            }
        }
        else if (str_eq(p, "users")) {
            for (int i = 0; i < NUSERS; i++) if (users[i].used) {
                term_puts(t, "  "); term_puts(t, users[i].name); term_puts(t, users[i].hash ? "  (с паролем)" : "  (без пароля)");
                if (i == cur_user) term_puts(t, "  <- вы"); term_putc(t, '\n');
            }
        }
        else if (str_eq(p, "calc")) { long v; if (calc_str(args, &v)) { char o[16]; fmt_long(v, o); term_puts(t, o); term_puts(t, "\n"); } else term_puts(t, "calc: пример  calc (2+3)*4\n"); }
        else if (str_eq(p, "lang")) { static const char *const C5[5] = { "ru", "en", "es", "de", "fr" }; int ok = 0; for (int i = 0; i < 5; i++) if (*args && str_eq(args, C5[i])) { ui_lang = i; ok = 1; } term_puts(t, ok ? LANG_NAME[ui_lang] : "lang ru|en|es|de|fr"); term_putc(t, '\n'); }
        else if (str_eq(p, "theme")) { set_theme(!ui_light); term_puts(t, ui_light ? "светлая тема\n" : "тёмная тема\n"); }
        else if (str_eq(p, "wall")) { int n = *args >= '0' && *args <= '3' ? *args - '0' : (wall_idx + 1) & 3; set_wall(n); term_puts(t, "обои сменены\n"); }
        else if (str_eq(p, "accent")) { int n = *args >= '0' && *args <= '5' ? *args - '0' : (accent_idx + 1) % 6; set_accent(n); term_puts(t, "акцент сменён\n"); }
        else if (str_eq(p, "notify")) { if (*args) { notify(args); snd_play(6); term_puts(t, "уведомление отправлено\n"); } else term_puts(t, "notify <текст>\n"); }
        else if (str_eq(p, "meow")) { term_puts(t, " /\\_/\\\n( o.o )  мяу!\n > ^ <\n"); snd_play(3); }
        else if (str_eq(p, "admin")) term_puts(t, is_admin(cur_user) ? "вы администратор: useradd, userdel, passwd <имя> <пароль>, sudo reboot|poweroff\n" : "вы обычный пользователь. Права админа у пользователя Lastep\n");
        else if (str_eq(p, "sudo")) {
            if (!is_admin(cur_user)) warn("Нет прав администратора"), term_puts(t, "нет прав: нужен администратор (Lastep)\n");
            else if (str_eq(args, "reboot")) request_exit(2);
            else if (str_eq(args, "poweroff")) request_exit(1);
            else term_puts(t, "sudo reboot | sudo poweroff\n");
        }
        else if (str_eq(p, "useradd")) {
          if (!is_admin(cur_user)) warn("Нет прав администратора"), term_puts(t, "нет прав: создавать пользователей может только администратор (Lastep)\n"); else {
            char *pw = args; while (*pw && *pw != ' ') pw++;
            if (*pw) { *pw++ = 0; while (*pw == ' ') pw++; }
            int e = -1; for (int i = 0; i < NUSERS; i++) if (!users[i].used) { e = i; break; }
            if (!*args) term_puts(t, "использование: useradd <имя> [пароль]\n");
            else if (user_find(args) >= 0) term_puts(t, "такой пользователь уже есть\n");
            else if (e < 0) term_puts(t, "нет места (максимум 4 пользователя)\n");
            else { str_cpy(users[e].name, args, 16); users[e].hash = pw_hash(pw); users[e].used = 1; term_puts(t, "пользователь создан\n"); }
        } }
        else if (str_eq(p, "passwd")) {
            char *sp = args; while (*sp && *sp != ' ') sp++;
            if (*sp && is_admin(cur_user)) { *sp++ = 0; while (*sp == ' ') sp++; int uu = user_find(args); if (uu < 0) term_puts(t, "нет такого пользователя\n"); else { users[uu].hash = pw_hash(sp); term_puts(t, "пароль пользователя изменён\n"); } }
            else if (cur_user < 0) term_puts(t, "нет активного пользователя\n");
            else { users[cur_user].hash = pw_hash(args); term_puts(t, *args ? "пароль изменён\n" : "пароль удалён\n"); }
        }
        else if (str_eq(p, "userdel")) {
            int u = user_find(args), cnt = 0; for (int i = 0; i < NUSERS; i++) cnt += users[i].used;
            if (!is_admin(cur_user)) warn("Нет прав администратора"), term_puts(t, "нет прав: удалять пользователей может только администратор (Lastep)\n");
            else if (u < 0) term_puts(t, "использование: userdel <имя>\n");
            else if (is_admin(u)) term_puts(t, "администратора удалить нельзя\n");
            else if (u == cur_user) term_puts(t, "нельзя удалить себя\n");
            else if (cnt < 2) term_puts(t, "должен остаться хотя бы один пользователь\n");
            else { users[u].used = 0; users[u].name[0] = 0; users[u].hash = 0; term_puts(t, "удалён\n"); }
        }
        else if (str_eq(p, "logout")) { do_logout(); return; }
        else if (str_eq(p, "hostname")) term_puts(t, "lastepos\n");
        else if (str_eq(p, "history")) { for (int k = t->hn - 1; k >= 0; k--) { term_puts(t, "  "); for (int q = 0; q < t->hlen[k]; q++) term_putc(t, t->hist[k][q]); term_putc(t, '\n'); } }
        else if (str_eq(p, "theme")) { if (*args >= '0' && *args <= '3') { wall_theme = *args - '0'; make_wall(); } else term_puts(t, "использование: theme 0-3\n"); }
        else if (str_eq(p, "neofetch")) {
            char cpu[16]; plat_cpu(cpu);
            term_puts(t, "  LastepOS 1.0\n  ядро: x86 32-бит, свой загрузчик\n  экран: 800x600, оболочка macOS+Win11\n  CPU: "); term_puts(t, cpu);
            term_puts(t, "\n  ОЗУ: "); term_num(t, plat_ram_mb()); term_puts(t, " МБ\n  время работы: "); term_num(t, (int)(now_ms / 1000)); term_puts(t, " с\n");
        } else if (str_eq(p, "ver")) term_puts(t, "LastepOS 1.0, графическая оболочка, 800x600\n");
        else if (str_eq(p, "uptime")) {
            u32 s = now_ms / 1000;
            term_2d(t, (int)(s / 3600)); term_putc(t, ':'); term_2d(t, (int)(s / 60 % 60)); term_putc(t, ':'); term_2d(t, (int)(s % 60));
            term_puts(t, "\n");
        } else if (str_eq(p, "mem")) {
            int mb = plat_ram_mb();
            if (mb > 0) { term_puts(t, "ОЗУ: "); term_num(t, mb); term_puts(t, " МБ\n"); } else term_puts(t, "ОЗУ: неизвестно\n");
        } else if (str_eq(p, "time")) {
            int h, m, s; plat_time(&h, &m, &s);
            term_2d(t, h); term_putc(t, ':'); term_2d(t, m); term_putc(t, ':'); term_2d(t, s);
            term_puts(t, "\n");
        } else if (str_eq(p, "date")) {
            int d, mo, y; plat_date(&d, &mo, &y);
            term_2d(t, d); term_putc(t, '.'); term_2d(t, mo); term_putc(t, '.'); term_num(t, y);
            term_puts(t, "\n");
        } else if (str_eq(p, "calc")) {
            int a = 0, b = 0, neg = 0, err = 0, ok = 1;
            const char *s = args;
            if (*s == '-') { neg = 1; s++; }
            if (*s < '0' || *s > '9') ok = 0;
            while (*s >= '0' && *s <= '9') a = a * 10 + (*s++ - '0');
            if (neg) a = -a;
            while (*s == ' ') s++;
            char op = *s;
            if (ok && (op == '+' || op == '-' || op == '*' || op == '/')) {
                s++; while (*s == ' ') s++;
                neg = 0; if (*s == '-') { neg = 1; s++; }
                if (*s < '0' || *s > '9') ok = 0;
                while (*s >= '0' && *s <= '9') b = b * 10 + (*s++ - '0');
                if (neg) b = -b;
            } else ok = 0;
            if (!ok) term_puts(t, "использование: calc <число> <+|-|*|/> <число>\n");
            else { int r = arith(a, op, b, &err); if (err) term_puts(t, "деление на ноль\n"); else { term_num(t, r); term_putc(t, '\n'); } }
        } else if (str_eq(p, "color")) {
            int v = -1;
            if (*args >= '0' && *args <= '9') v = *args - '0';
            else if (*args >= 'a' && *args <= 'f') v = *args - 'a' + 10;
            if (v <= 0) term_puts(t, "использование: color <1-9|a-f>\n"); else t->fg = vga_pal[v];
        } else if (str_eq(p, "start")) {
            int found = 0;
            for (unsigned i = 0; i < sizeof(START_NAMES) / sizeof(START_NAMES[0]); i++)
                if (str_eq(args, START_NAMES[i].n)) { open_app(START_NAMES[i].t); found = 1; }
            if (!found) term_puts(t, "использование: start calc|notepad|paint|mines|snake|ttt|clock|files|tasks|about|term\n");
        } else if (str_eq(p, "exit")) { close_win((int)(w - wins)); return; }
        else if (str_eq(p, "reboot")) { request_exit(2); return; }
        else if (str_eq(p, "shutdown") || str_eq(p, "halt")) { request_exit(1); return; }
        else { term_puts(t, "неизвестная команда: "); term_puts(t, p); term_puts(t, "  (help - список)\n"); }
    }
    term_puts(t, "lastep> ");
}

static void term_init(Win *w) {
    TermSt *t = &w->u.t;
    t->fg = 0xD8D8DE; t->len = 0; t->hn = 0; t->hpos = -1;
    term_clear(t);
    term_puts(t, "LastepOS [версия 1.0]\nВведите help для списка команд.\n\nlastep> ");
}

/* ---- калькулятор ---- */
static void calc_apply(CalcSt *c) {
    int err = 0;
    c->acc = c->op ? arith(c->acc, c->op, c->cur, &err) : c->cur;
    if (err) c->err = 1;
    c->cur = c->acc;
}
static void calc_press(CalcSt *c, int code) {
    if (c->err && code != 15) return;
    if (code <= 9) {
        if (c->fresh) { c->cur = 0; c->fresh = 0; }
        if (c->cur < 100000000 && c->cur > -100000000) c->cur = c->cur < 0 ? c->cur * 10 - code : c->cur * 10 + code;
    } else if (code == 10 || code == 11 || code == 12 || code == 13) {
        if (!c->fresh) calc_apply(c);
        c->op = "+-*/"[code - 10]; c->fresh = 1;
    } else if (code == 14) { if (!c->fresh || c->op) calc_apply(c); c->op = 0; c->fresh = 1; }
    else if (code == 15) { c->acc = c->cur = c->op = c->err = 0; c->fresh = 0; }
    else if (code == 16) { if (!c->fresh) c->cur /= 10; }
    else if (code == 17) c->cur = (int)(0u - (u32)c->cur);
}
static const struct { const char *l; int code, col, row, span; } calc_btn[] = {
    {"C", 15, 0, 0, 1}, {"<", 16, 1, 0, 1}, {"+/-", 17, 2, 0, 1}, {"/", 13, 3, 0, 1},
    {"7", 7, 0, 1, 1}, {"8", 8, 1, 1, 1}, {"9", 9, 2, 1, 1}, {"*", 12, 3, 1, 1},
    {"4", 4, 0, 2, 1}, {"5", 5, 1, 2, 1}, {"6", 6, 2, 2, 1}, {"-", 11, 3, 2, 1},
    {"1", 1, 0, 3, 1}, {"2", 2, 1, 3, 1}, {"3", 3, 2, 3, 1}, {"+", 10, 3, 3, 1},
    {"0", 0, 0, 4, 2}, {"=", 14, 2, 4, 2},
};
#define CALC_NB 18
static void calc_rect(int i, int *x, int *y, int *w, int *h) {
    *x = 12 + calc_btn[i].col * 52; *y = 84 + calc_btn[i].row * 44;
    *w = calc_btn[i].span * 52 - 6; *h = 38;
}

/* ---- блокнот ---- */
static void note_key(NoteSt *n, u16 c) {
    if (c == K_LEFT) { if (n->pos > 0) n->pos--; }
    else if (c == K_RIGHT) { if (n->pos < n->len) n->pos++; }
    else if (c == K_HOME) { while (n->pos > 0 && n->text[n->pos - 1] != '\n') n->pos--; }
    else if (c == K_END) { while (n->pos < n->len && n->text[n->pos] != '\n') n->pos++; }
    else if (c == K_DEL) { if (n->pos < n->len) { for (int i = n->pos; i < n->len - 1; i++) n->text[i] = n->text[i + 1]; n->len--; } }
    else if (c == '\b') { if (n->pos > 0) { for (int i = n->pos - 1; i < n->len - 1; i++) n->text[i] = n->text[i + 1]; n->pos--; n->len--; } }
    else if ((c == '\n' || c >= 32) && c < 0xE000) {
        if (n->len < NOTE_MAX - 1) {
            for (int i = n->len; i > n->pos; i--) n->text[i] = n->text[i - 1];
            n->text[n->pos++] = c; n->len++;
        }
    }
}
static void note_vert(NoteSt *n, int cols, int dir) {
    int r = 0, c = 0, r0 = 0, c0 = 0;
    for (int i = 0; i <= n->len; i++) { if (i == n->pos) { r0 = r; c0 = c; break; } if (n->text[i] == '\n') { r++; c = 0; } else if (++c >= cols) { r++; c = 0; } }
    int tr = r0 + dir, best = -1; r = 0; c = 0;
    if (tr < 0) return;
    for (int i = 0; i <= n->len; i++) {
        if (r == tr && c <= c0) best = i;
        if (r > tr) break;
        if (i == n->len) break;
        if (n->text[i] == '\n') { r++; c = 0; } else if (++c >= cols) { r++; c = 0; }
    }
    if (best >= 0) n->pos = best;
}
static void note_save(Win *w) {
    NoteSt *n = &w->u.n;
    int f = n->fid;
    if (f < 0 || !fs[f].used) {
        char nm[24]; fs_new_name(nm);
        f = fs_create(nm);
        if (f < 0) { n->msg = 2; n->msg_until = now_ms + 3000; return; }
        n->fid = f;
    }
    for (int i = 0; i < n->len; i++) fs[f].text[i] = n->text[i];
    fs[f].len = n->len;
    set_title(w, "Блокнот", fs[f].name);
    n->msg = 1; n->msg_until = now_ms + 3000;
}
static int open_note_file(int fid) {
    { const char *n = fs[fid].name; int l = 0; while (n[l]) l++; if (l > 5 && n[l-5]=='.' && n[l-4]=='h' && n[l-3]=='t' && n[l-2]=='m' && n[l-1]=='l') return open_web_file(fid); }
    if (has_exe_ext(fs[fid].name)) {
        int ti = open_app(APP_TERM);
        if (ti < 0) return -1;
        TermSt *t = &wins[ti].u.t;
        term_puts(t, fs[fid].name); term_puts(t, "\n");
        run_exe(t, fid);
        term_puts(t, "lastep> ");
        return ti;
    }
    int i = open_app(APP_NOTE);
    if (i < 0) return -1;
    NoteSt *n = &wins[i].u.n;
    for (int k = 0; k < fs[fid].len; k++) n->text[k] = fs[fid].text[k];
    n->len = fs[fid].len; n->pos = n->len; n->fid = fid;
    set_title(&wins[i], "Блокнот", fs[fid].name);
    return i;
}

/* ---- Paint ---- */
static void paint_dot(int x, int y, int r, u8 c) {
    for (int j = -r; j <= r; j++) for (int i = -r; i <= r; i++) {
        if (i * i + j * j > r * r + r / 2) continue;
        int xx = x + i, yy = y + j;
        if (xx >= 0 && xx < PW && yy >= 0 && yy < PH) cv[yy * PW + xx] = c;
    }
}
static void paint_line(int x0, int y0, int x1, int y1, int r, u8 c) {
    int dx = x1 > x0 ? x1 - x0 : x0 - x1, dy = y1 > y0 ? y0 - y1 : y1 - y0;
    int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, err = dx + dy;
    for (;;) {
        paint_dot(x0, y0, r, c);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}
static void paint_fill(int x, int y, u8 nc) {
    static short stk[2048][2];
    if (x < 0 || x >= PW || y < 0 || y >= PH) return;
    u8 oc = cv[y * PW + x];
    if (oc == nc) return;
    int sp = 0;
    stk[sp][0] = (short)x; stk[sp][1] = (short)y; sp++;
    while (sp) {
        sp--; int px_ = stk[sp][0], py_ = stk[sp][1];
        if (cv[py_ * PW + px_] != oc) continue;
        int xl = px_, xr = px_;
        while (xl > 0 && cv[py_ * PW + xl - 1] == oc) xl--;
        while (xr < PW - 1 && cv[py_ * PW + xr + 1] == oc) xr++;
        for (int i = xl; i <= xr; i++) cv[py_ * PW + i] = nc;
        for (int d = -1; d <= 1; d += 2) {
            int ny = py_ + d, in_span = 0;
            if (ny < 0 || ny >= PH) continue;
            for (int i = xl; i <= xr; i++) {
                if (cv[ny * PW + i] == oc) {
                    if (!in_span && sp < 2048) { stk[sp][0] = (short)i; stk[sp][1] = (short)ny; sp++; }
                    in_span = 1;
                } else in_span = 0;
            }
        }
    }
}
static void shape_draw(int x0, int y0, int x1, int y1) {
    int r = p_size == 1 ? 0 : p_size == 3 ? 1 : 3; u8 c = (u8)p_col;
    if (p_tool == 3) paint_line(x0, y0, x1, y1, r, c);
    else if (p_tool == 4) { paint_line(x0, y0, x1, y0, r, c); paint_line(x1, y0, x1, y1, r, c); paint_line(x1, y1, x0, y1, r, c); paint_line(x0, y1, x0, y0, r, c); }
    else {
        int cx = (x0 + x1) / 2, cy = (y0 + y1) / 2, rx = (x1 > x0 ? x1 - x0 : x0 - x1) / 2, ry = (y1 > y0 ? y1 - y0 : y0 - y1) / 2, px_ = 0, py_ = 0;
        for (int i = 0; i <= 60; i++) {
            int sn = sin60[i % 60], cs = sin60[(i + 15) % 60], X = cx + rx * cs / 1000, Y = cy - ry * sn / 1000;
            if (i) paint_line(px_, py_, X, Y, r, c);
            px_ = X; py_ = Y;
        }
    }
}
static void paint_stroke_to(int x, int y) {
    u8 c = p_tool == 1 ? 15 : (u8)p_col;
    int r = p_tool == 1 ? 4 : (p_size == 1 ? 0 : p_size == 3 ? 1 : 3);
    paint_line(pl_x, pl_y, x, y, r, c);
    pl_x = x; pl_y = y;
}

/* ---- Сапёр ---- */
static void mines_new(MineSt *m) {
    for (int i = 0; i < 81; i++) m->mine[i] = m->st[i] = m->cnt[i] = 0;
    m->state = m->placed = m->flags = 0;
}
static void mines_place(MineSt *m, int safe) {
    int n = 0;
    while (n < 10) { int i = (int)(rnd() % 81); if (i == safe || m->mine[i]) continue; m->mine[i] = 1; n++; }
    for (int i = 0; i < 81; i++) {
        int c = 0, r = i / 9, k = i % 9;
        for (int dr = -1; dr <= 1; dr++) for (int dc = -1; dc <= 1; dc++) {
            int nr = r + dr, nc = k + dc;
            if (nr >= 0 && nr < 9 && nc >= 0 && nc < 9 && m->mine[nr * 9 + nc]) c++;
        }
        m->cnt[i] = (u8)c;
    }
    m->placed = 1; m->t0 = now_ms;
}
static void mines_reveal(MineSt *m, int i) {
    if (m->st[i] != 0) return;
    m->st[i] = 1;
    if (m->mine[i]) { m->state = 2; return; }
    if (m->cnt[i] == 0) {
        int r = i / 9, k = i % 9;
        for (int dr = -1; dr <= 1; dr++) for (int dc = -1; dc <= 1; dc++) {
            int nr = r + dr, nc = k + dc;
            if (nr >= 0 && nr < 9 && nc >= 0 && nc < 9) mines_reveal(m, nr * 9 + nc);
        }
    }
}
static void mines_check(MineSt *m) {
    int hidden = 0;
    for (int i = 0; i < 81; i++) if (m->st[i] != 1) hidden++;
    if (m->state == 0 && hidden == 10) {
        m->state = 1; m->flags = 10;
        for (int i = 0; i < 81; i++) if (m->mine[i]) m->st[i] = 2;
    }
    if (m->state) m->t_end = now_ms;
}

/* ---- Змейка ---- */
static int snake_best;
#define SN_W 20
#define SN_H 15
static void snake_food(SnakeSt *s) {
    for (;;) {
        int x = (int)(rnd() % SN_W), y = (int)(rnd() % SN_H), ok = 1;
        for (int i = 0; i < s->len; i++) if (s->x[i] == x && s->y[i] == y) { ok = 0; break; }
        if (ok) { s->fx = x; s->fy = y; return; }
    }
}
static void snake_new(SnakeSt *s) {
    s->len = 3; s->dir = s->ndir = 1; s->score = 0; s->alive = 1; s->paused = 0; s->last = now_ms;
    for (int i = 0; i < 3; i++) { s->x[i] = (u8)(10 - i); s->y[i] = 7; }
    snake_food(s);
}
static int snake_period(SnakeSt *s) { int p = 150 - s->score * 4; return p < 60 ? 60 : p; }
static void snake_step(SnakeSt *s) {
    if ((s->ndir + 2) % 4 != s->dir) s->dir = s->ndir;
    int nx = s->x[0] + (s->dir == 1) - (s->dir == 3), ny = s->y[0] + (s->dir == 2) - (s->dir == 0);
    int eat = nx == s->fx && ny == s->fy;
    if (nx < 0 || nx >= SN_W || ny < 0 || ny >= SN_H) { s->alive = 0; return; }
    int upto = eat ? s->len : s->len - 1;
    for (int i = 0; i < upto; i++) if (s->x[i] == nx && s->y[i] == ny) { s->alive = 0; return; }
    if (eat && s->len < 299) s->len++;
    for (int i = s->len - 1; i > 0; i--) { s->x[i] = s->x[i - 1]; s->y[i] = s->y[i - 1]; }
    s->x[0] = (u8)nx; s->y[0] = (u8)ny;
    if (eat) { s->score++; if (s->score > snake_best) snake_best = s->score; if (s->len >= 299) s->alive = 0; else snake_food(s); }
}
static int dir_from_key(u16 c) {
    if (c == K_UP || c == 'w' || c == 'W' || c == 0x446 || c == 0x426) return 0;
    if (c == K_RIGHT || c == 'd' || c == 'D' || c == 0x432 || c == 0x412) return 1;
    if (c == K_DOWN || c == 's' || c == 'S' || c == 0x44B || c == 0x42B) return 2;
    if (c == K_LEFT || c == 'a' || c == 'A' || c == 0x444 || c == 0x424) return 3;
    return -1;
}

/* ---- Крестики-нолики ---- */
static int ttt_winner(const u8 *b) {
    static const u8 L[8][3] = { {0,1,2},{3,4,5},{6,7,8},{0,3,6},{1,4,7},{2,5,8},{0,4,8},{2,4,6} };
    for (int i = 0; i < 8; i++)
        if (b[L[i][0]] && b[L[i][0]] == b[L[i][1]] && b[L[i][0]] == b[L[i][2]]) return b[L[i][0]];
    return 0;
}
static int ttt_full(const u8 *b) { for (int i = 0; i < 9; i++) if (!b[i]) return 0; return 1; }
static int minimax(u8 *b, int turn) {          /* оценка для O: +1 побеждает O, -1 побеждает X */
    int w = ttt_winner(b);
    if (w == 2) return 1;
    if (w == 1) return -1;
    int any = 0, best = turn == 2 ? -2 : 2;
    for (int i = 0; i < 9; i++) if (!b[i]) {
        any = 1; b[i] = (u8)turn;
        int v = minimax(b, 3 - turn);
        b[i] = 0;
        if (turn == 2 ? v > best : v < best) best = v;
    }
    return any ? best : 0;
}
static void ttt_finish(TttSt *g) {
    int w = ttt_winner(g->b);
    if (w == 1) { g->over = 1; g->w++; g->status = 1; }
    else if (w == 2) { g->over = 1; g->l++; g->status = 2; }
    else if (ttt_full(g->b)) { g->over = 1; g->d++; g->status = 3; }
}
static void ttt_ai(TttSt *g) {
    int best = -2, cand[9], nc = 0;
    for (int i = 0; i < 9; i++) if (!g->b[i]) {
        g->b[i] = 2; int v = minimax(g->b, 1); g->b[i] = 0;
        if (v > best) { best = v; nc = 0; }
        if (v == best) cand[nc++] = i;
    }
    if (nc) g->b[cand[rnd() % (u32)nc]] = 2;
}
static void ttt_new(TttSt *g) { for (int i = 0; i < 9; i++) g->b[i] = 0; g->over = 0; g->status = 0; }

/* ================= окна ================= */
static const char *const app_title[APP_COUNT] = {
    "Терминал", "Калькулятор", "Блокнот", "О системе LastepOS", "Paint", "Сапёр", "Змейка",
    "Крестики-нолики", "Часы", "Проводник", "Диспетчер задач", "Календарь", "Настройки", "Браузер", "Пианино", "2048", "Craft 3D", "Память", "Пинг-понг", "Лабиринт 3D", "Lastep AI", "Тетрис", "Арканоид", "Flappy Cat", "Таймер", "Монитор"
};
static const char *const app_label[APP_COUNT] = {
    "Терминал", "Калькулятор", "Блокнот", "О системе", "Paint", "Сапёр", "Змейка",
    "Крестики", "Часы", "Проводник", "Диспетчер", "Календарь", "Настройки", "Браузер", "Пианино", "2048", "Craft", "Память", "Пинг-понг", "Лабиринт 3D", "Lastep AI", "Тетрис", "Арканоид", "Flappy Cat", "Таймер", "Монитор"
};
static const char *const app_en[APP_COUNT] = {
    "term", "calc", "notepad", "about", "paint", "mines", "snake", "ttt", "clock", "files", "tasks", "cal", "settings", "web", "piano", "2048", "craft", "memory", "pong", "maze", "ai", "tetris", "breakout", "flappy", "timer", "monitor"
};
static const int PIN[APP_COUNT] = { APP_TERM, APP_FILES, APP_WEB, APP_AI, APP_NOTE, APP_CALC, APP_PAINT, APP_PIANO, APP_CRAFT, APP_MAZE, APP_SET,
                                    APP_SNAKE, APP_CLOCK, APP_MINES, APP_TTT, APP_TASKS, APP_CAL, APP_2048, APP_MEM, APP_PONG, APP_TETRIS, APP_BREAK, APP_FLAP, APP_TIMER, APP_MON, APP_ABOUT };
#define NDOCK 13

static void set_title(Win *w, const char *a, const char *b) {
    int n = 0;
    while (a[n] && n < 40) { w->tbuf[n] = a[n]; n++; }
    if (b) { w->tbuf[n++] = ' '; w->tbuf[n++] = '-'; w->tbuf[n++] = ' '; for (int i = 0; b[i] && n < 46; i++) w->tbuf[n++] = b[i]; }
    w->tbuf[n] = 0;
    w->title = w->tbuf;
}
static void front(int i) {
    int k = 0;
    while (k < nz && zo[k] != i) k++;
    if (k == nz) { zo[nz++] = i; return; }
    for (; k < nz - 1; k++) zo[k] = zo[k + 1];
    zo[nz - 1] = i;
}
static int top_active(void) {
    for (int k = nz - 1; k >= 0; k--) if (!wins[zo[k]].min) return zo[k];
    return -1;
}
static void close_win(int i) {
    snd_play(2);
    wins[i].used = 0;
    int k = 0;
    for (int j = 0; j < nz; j++) if (zo[j] != i) zo[k++] = zo[j];
    nz = k;
    dirty = 1;
}
static int task_list(int *idx) {
    int n = 0;
    for (int i = 0; i < MAXW; i++) if (wins[i].used) idx[n++] = i;
    return n;
}
static int open_app(int type) {
    pet_ev(2048, 2200); rec_push(type);
    if (type == APP_PAINT || type == APP_TASKS || type == APP_CRAFT || type == APP_AI) {
        for (int i = 0; i < MAXW; i++) if (wins[i].used && wins[i].type == type) { wins[i].min = 0; front(i); dirty = 1; return i; }
    }
    int i = 0;
    while (i < MAXW && wins[i].used) i++;
    if (i == MAXW) return -1;
    Win *w = &wins[i];
    int n = 0; for (int j = 0; j < MAXW; j++) if (wins[j].used) n++;
    w->used = 1; w->type = type; w->min = 0; w->max = 0; w->t0 = now_ms; bounce_type = type; bounce_t0 = now_ms;
    set_title(w, app_title[type], 0);
    w->x = 70 + (n % 6) * 28; w->y = 44 + (n % 6) * 26;
    int cw = 0, ch = 0;
    switch (type) {
    case APP_TERM:  cw = TCOLS * 8 + 32; ch = TROWS * 16 + 24; term_init(w); break;
    case APP_CALC:  cw = 226; ch = 310; w->u.c.acc = w->u.c.cur = w->u.c.op = w->u.c.err = 0; w->u.c.fresh = 0; break;
    case APP_NOTE:  cw = 480; ch = 340; w->u.n.len = w->u.n.pos = 0; w->u.n.fid = -1; w->u.n.msg = 0; w->u.n.qlen = w->u.n.finding = 0; break;
    case APP_ABOUT: cw = 400; ch = 180; break;
    case APP_PAINT: cw = 452; ch = 356; break;
    case APP_MINES: cw = 214; ch = 262; mines_new(&w->u.m); break;
    case APP_SNAKE: cw = 336; ch = 282; rng ^= now_ms * 2654435761u; snake_new(&w->u.s); break;
    case APP_TTT:   cw = 224; ch = 290; w->u.g.w = w->u.g.d = w->u.g.l = 0; ttt_new(&w->u.g); break;
    case APP_CLOCK: cw = 240; ch = 380; break;
    case APP_FILES: cw = 372; ch = 312; w->u.l.sel = -1; w->u.l.last_row = -1; w->u.l.last_ms = 0; break;
    case APP_WEB:   cw = 560; ch = 430; w->u.web.page = 0; w->u.web.scroll = 0; w->u.web.fid = -1; w->u.web.hn = 0; w->u.web.content_h = 0; break;
    case APP_CAL:   cw = 280; ch = 330; w->u.l.sel = 0; break;
    case APP_SET:   cw = 320; ch = 462; break;
    case APP_PIANO: cw = 440; ch = 262; break;
    case APP_2048:  cw = 344; ch = 430; g48_new(&w->u.g48); break;
    case APP_CRAFT: cw = 480; ch = 360; craft_new(&w->u.cr); break;
    case APP_MEM:   cw = 344; ch = 400; mem_new(&w->u.mem); break;
    case APP_PONG:  cw = 420; ch = 320; pong_new(&w->u.pg); break;
    case APP_TETRIS: cw = 330; ch = 392; tt_new(&w->u.gm); break;
    case APP_BREAK: cw = 384; ch = 364; bk_new(&w->u.gm); break;
    case APP_FLAP:  cw = 324; ch = 412; fl_new(&w->u.gm); break;
    case APP_TIMER: cw = 320; ch = 232; tm_new(&w->u.gm); break;
    case APP_MON:   cw = 380; ch = 330; break;
    case APP_MAZE:  cw = 420; ch = 330; maze_new(&w->u.mz); break;
    case APP_AI:    cw = 460; ch = 400; ai_open(); break;
    case APP_TASKS: cw = 340; ch = 330; w->u.l.sel = -1; break;
    }
    w->w = cw + 2 * BORDER; w->h = ch + 2 * BORDER + TITLE_H + 1;
    if (w->x + w->w > SW) w->x = SW - w->w;
    if (w->x < RAILR) w->x = RAILR; if (w->y + w->h > DOCK_Y) w->y = DOCK_Y - w->h; if (w->y < MBAR_H + 4) w->y = MBAR_H + 4;
    if (w->x < 0) w->x = 0;
    w->rx = w->x; w->ry = w->y; w->rw = w->w; w->rh = w->h;
    front(i);
    dirty = 1;
    snd_play(1);
    return i;
}
static const u16 NOTE_HZ[24] = { 262, 277, 294, 311, 330, 349, 370, 392, 415, 440, 466, 494, 523, 554, 587, 622, 659, 698, 740, 784, 831, 880, 932, 988 };
static const signed char TUNES[3][18] = { { 4, 4, 5, 7, 7, 5, 4, 2, 0, 0, 2, 4, 4, 2, 2, -1 }, { 7, 12, 12, 11, 12, 9, 7, 7, 16, 16, 14, 16, 12, 9, 12, -1 }, { 0, 2, 4, 5, 7, 9, 11, 12, 11, 9, 7, 5, 4, 2, 0, -1 } };
static const u16 TUNE_MS[3] = { 340, 300, 230 };
static int spk_sem = -1, pl_tune = -1, pl_pos; static u32 spk_off, pl_next;
static void spk_note(int sem, u32 dur) { if (sem < 0 || sem > 23) return; plat_beep(NOTE_HZ[sem]); spk_sem = sem; spk_off = now_ms + dur; dirty = 1; }
static const u16 SND[13][12] = {
    { 1900, 8, 0 }, { 660, 45, 990, 70, 0 }, { 880, 35, 620, 55, 0 },
    { 523, 110, 659, 110, 784, 110, 1047, 260, 0 }, { 784, 120, 659, 120, 523, 120, 392, 300, 0 }, { 220, 160, 0 },
    { 1175, 60, 1568, 130, 0 }, { 700, 25, 990, 35, 0 }, { 523, 50, 659, 50, 784, 50, 1047, 130, 0 }, { 392, 150, 330, 150, 262, 150, 196, 360, 0 },
    { 659, 70, 784, 70, 988, 70, 1319, 220, 0 }, { 300, 12, 0 }, { 1568, 110, 1175, 110, 1568, 110, 1175, 110, 1568, 220, 0 } };
static const u16 *snd_cur; static int snd_i; static u32 snd_next;
static void snd_play(int id) { if (!snd_on || pl_tune >= 0 || spk_sem >= 0) return; snd_cur = SND[id]; snd_i = 0; snd_next = now_ms; }

/* ================= Craft 3D (воксельная песочница, рейкастинг DDA, целые числа) ================= */
static int sin_d(int a);
static int cos_d(int a);
static const u32 BC[9] = { 0, 0x5DBB3A, 0x8B5A2B, 0x7D7F86, 0x6B4A2A, 0x2E8B2E, 0xC8A064, 0x7D7F86, 0x1A1A1F };
static const char *const BN[9] = { "", "Трава", "Земля", "Камень", "Дерево", "Листва", "Доски", "Уголь", "Бедрок" };
#define CIDX(x, y, z) (((z) * CD + (y)) * CW + (x))
#define CRW_R 120
#define CRH_R 72
static int cr_get(const CraftSt *c, int x, int y, int z) {
    if (x < 0 || y < 0 || x >= CW || y >= CD || z < 0) return 8;
    if (z >= CH) return 0;
    return cr_world[CIDX(x, y, z)];
}
static int cr_box(const CraftSt *c, int x, int y, int z) {
    static const int zs[3] = { 0, 220, 430 };
    for (int k = 0; k < 3; k++) for (int q = 0; q < 4; q++)
        if (cr_get(c, (x + (q & 1 ? 72 : -72)) >> 8, (y + (q & 2 ? 72 : -72)) >> 8, (z + zs[k]) >> 8)) return 1;
    return 0;
}
static void craft_new(CraftSt *c) {
    int g[5][5]; static u8 hs[CD][CW];
    rng ^= now_ms * 2654435761u;
    for (int i = 0; i < 5; i++) for (int j = 0; j < 5; j++) g[i][j] = 3 + (int)(rnd() % 4);
    for (int y = 0; y < CD; y++) for (int x = 0; x < CW; x++) {
        int gx = x / 8, gy = y / 8, fx = x % 8, fy = y % 8;
        int top = g[gy][gx] * (8 - fx) + g[gy][gx + 1 > 4 ? 4 : gx + 1] * fx;
        int bot = g[gy + 1 > 4 ? 4 : gy + 1][gx] * (8 - fx) + g[gy + 1 > 4 ? 4 : gy + 1][gx + 1 > 4 ? 4 : gx + 1] * fx;
        int h = (top * (8 - fy) + bot * fy + 32) / 64; if (h < 3) h = 3; if (h > 7) h = 7;
        hs[y][x] = h;
        for (int z = 0; z < CH; z++) {
            int b = z == 0 ? 8 : z <= h - 3 ? 3 : z < h ? 2 : z == h ? 1 : 0;
            if (b == 3 && z > 0 && rnd() % 100 < 6) b = 7;
            cr_world[CIDX(x, y, z)] = (u8)b;
        }
    }
    for (int k = 0; k < 14; k++) {
        int x = 3 + (int)(rnd() % (CW - 6)), y = 3 + (int)(rnd() % (CD - 6));
        int dx = x - CW / 2, dy = y - CD / 2; if (dx * dx + dy * dy < 12) continue;
        int h = hs[y][x];
        for (int z = h + 1; z <= h + 3; z++) cr_world[CIDX(x, y, z)] = 4;
        for (int z = h + 3; z <= h + 4; z++) { int r = z == h + 3 ? 2 : 1;
            for (int yy = -r; yy <= r; yy++) for (int xx = -r; xx <= r; xx++)
                if (cr_world[CIDX(x + xx, y + yy, z)] == 0) cr_world[CIDX(x + xx, y + yy, z)] = 5; }
    }
    for (int i = 0; i < 9; i++) c->inv[i] = 0;
    c->inv[2] = 8; c->inv[6] = 4; c->sel = 2; c->mined = 0;
    c->px = CW / 2 * 256 + 128; c->py = CD / 2 * 256 + 128; c->pz = (hs[CD / 2][CW / 2] + 1) * 256;
    c->vz = 0; c->yaw = 0; c->pitch = 0; c->mvf = c->mvs = 0; c->mvt = 0; c->ground = 0; c->last = now_ms;
}
static void craft_step(CraftSt *c, u32 ms) {
    int vx = 0, vy = 0, blocked = 0;
    if (ms < c->mvt) {
        int ca = cos_d(c->yaw), sa = sin_d(c->yaw);
        vx = (ca * c->mvf + sa * c->mvs) * 24 / 256; vy = (sa * c->mvf - ca * c->mvs) * 24 / 256;
    }
    if (vx) { if (!cr_box(c, c->px + vx, c->py, c->pz)) c->px += vx; else blocked = 1; }
    if (vy) { if (!cr_box(c, c->px, c->py + vy, c->pz)) c->py += vy; else blocked = 1; }
    if (blocked && c->ground) c->vz = 62;
    c->vz -= 6; if (c->vz < -110) c->vz = -110;
    c->ground = 0;
    if (!cr_box(c, c->px, c->py, c->pz + c->vz)) c->pz += c->vz;
    else { if (c->vz < 0) c->ground = 1; c->vz = 0; }
    if (c->pz < 256) c->pz = 256;
}
static int cr_f[8];
static void cr_basis(const CraftSt *c) {
    int ca = cos_d(c->yaw), sa = sin_d(c->yaw), cp = cos_d(c->pitch), sp = sin_d(c->pitch);
    cr_f[0] = ca * cp / 256; cr_f[1] = sa * cp / 256; cr_f[2] = sp;
    cr_f[3] = sa; cr_f[4] = -ca;
    cr_f[5] = -ca * sp / 256; cr_f[6] = -sa * sp / 256; cr_f[7] = cp;
}
static void cr_dir(int i, int j, int *d) {
    int u = i - CRW_R / 2, v = CRH_R / 2 - j;
    d[0] = (cr_f[0] * 80 + cr_f[3] * u + cr_f[5] * v) / 80;
    d[1] = (cr_f[1] * 80 + cr_f[4] * u + cr_f[6] * v) / 80;
    d[2] = (cr_f[2] * 80 + cr_f[7] * v) / 80;
}
/* h: bx,by,bz, ось, знак шага, t, блок */
static int cr_ray(const CraftSt *c, int ox, int oy, int oz, const int *d, int maxt, int *h) {
    int bx = ox >> 8, by = oy >> 8, bz = oz >> 8;
    int sx = d[0] < 0 ? -1 : 1, sy = d[1] < 0 ? -1 : 1, sz = d[2] < 0 ? -1 : 1;
    int ax = d[0] < 0 ? -d[0] : d[0], ay = d[1] < 0 ? -d[1] : d[1], az = d[2] < 0 ? -d[2] : d[2];
    int tdx = ax ? 1048576 / ax : 0x3FFFFFFF, tdy = ay ? 1048576 / ay : 0x3FFFFFFF, tdz = az ? 1048576 / az : 0x3FFFFFFF;
    int fx = ox & 255, fy = oy & 255, fz = oz & 255;
    int tmx = ax ? (sx > 0 ? 256 - fx : fx) * tdx / 256 : tdx, tmy = ay ? (sy > 0 ? 256 - fy : fy) * tdy / 256 : tdy, tmz = az ? (sz > 0 ? 256 - fz : fz) * tdz / 256 : tdz;
    for (int n = 0; n < 70; n++) {
        int axis, t;
        if (tmx <= tmy && tmx <= tmz) { axis = 0; t = tmx; bx += sx; tmx += tdx; }
        else if (tmy <= tmz) { axis = 1; t = tmy; by += sy; tmy += tdy; }
        else { axis = 2; t = tmz; bz += sz; tmz += tdz; }
        if (t > maxt) return 0;
        if (bz < 0) return 0;
        if (bz >= CH && sz > 0) return 0;
        int b = cr_get(c, bx, by, bz);
        if (b) { h[0] = bx; h[1] = by; h[2] = bz; h[3] = axis; h[4] = axis == 0 ? sx : axis == 1 ? sy : sz; h[5] = t; h[6] = b; return b; }
    }
    return 0;
}
static int cr_shade(u32 col, int k) { int r = (col >> 16 & 255) * k >> 8, g = (col >> 8 & 255) * k >> 8, b = (col & 255) * k >> 8; return (r << 16) | (g << 8) | b; }
static u32 cr_pix(const CraftSt *c, int ox, int oy, int oz, const int *d, const int *h) {
    int t = h[5], hx = ox + d[0] * t / 4096, hy = oy + d[1] * t / 4096, hz = oz + d[2] * t / 4096, u, v;
    if (h[3] == 2) { u = hx & 255; v = hy & 255; } else if (h[3] == 0) { u = hy & 255; v = hz & 255; } else { u = hx & 255; v = hz & 255; }
    if (h[0] < 0 || h[1] < 0 || h[0] >= CW || h[1] >= CD) return 0xB4D8F4;
    int tu = u >> 5, tv = v >> 5, b = h[6];
    int nz = (tu * 7 + tv * 13 + h[0] * 3 + h[1] * 5 + h[2] * 11 + h[3] * 17); nz = (nz * 2654435761u) >> 28 & 7;
    u32 col = BC[b];
    if (b == 1) { if (h[3] == 2 && h[4] < 0) col = 0x5DBB3A; else if (h[3] == 2) col = BC[2]; else col = tv >= 6 ? 0x5DBB3A : BC[2]; }
    else if (b == 4 && h[3] != 2) { if ((tu & 1) == 0) col = 0x573C20; }
    else if (b == 4) col = tu == 0 || tv == 0 || tu == 7 || tv == 7 ? 0x6B4A2A : 0xB08850;
    else if (b == 7 && nz < 2) col = 0x1E1E24;
    else if (b == 6 && (tv & 3) == 3) col = 0x8E6F40;
    int k = h[3] == 2 ? (h[4] < 0 ? 256 : 120) : h[3] == 0 ? 205 : 170;
    k = k * (224 + nz * 4) >> 8;
    if (b == 5) k = k * (190 + nz * 9) >> 8;
    int dist = t >> 8; int f = dist * 255 / (26 * 16); if (f > 190) f = 190;
    return mix(cr_shade(col, k), 0xBFE4FF, f);
}
static void craft_hit(CraftSt *c, int i, int j, int place) {
    int d[3], h[8]; cr_basis(c); cr_dir(i, j, d);
    int b = cr_ray(c, c->px, c->py, c->pz + 400, d, 5 * 4096, h);
    if (!b) return;
    if (!place) {
        if (b == 8) { warn("Бедрок сломать нельзя"); return; }
        c->inv[b == 1 ? 2 : b]++; cr_world[CIDX(h[0], h[1], h[2])] = 0; c->mined++; snd_play(0);
    } else {
        int x = h[0], y = h[1], z = h[2];
        if (h[3] == 0) x -= h[4]; else if (h[3] == 1) y -= h[4]; else z -= h[4];
        if (x < 0 || y < 0 || z < 0 || x >= CW || y >= CD || z >= CH || cr_world[CIDX(x, y, z)] || c->inv[c->sel] <= 0) return;
        cr_world[CIDX(x, y, z)] = (u8)c->sel;
        if (cr_box(c, c->px, c->py, c->pz)) { cr_world[CIDX(x, y, z)] = 0; return; }
        c->inv[c->sel]--; snd_play(0);
    }
}
static void craft_craft(CraftSt *c) { if (c->inv[4] > 0) { c->inv[4]--; c->inv[6] += 4; snd_play(1); } else warn("Нужно дерево для досок"); }
static void craft_view(const CraftSt *c, int vx0, int vy0) {
    int d[3], h[8], ox = c->px, oy = c->py, oz = c->pz + 400;
    cr_basis(c);
    for (int j = 0; j < CRH_R; j++) for (int i = 0; i < CRW_R; i++) {
        cr_dir(i, j, d);
        u32 col;
        if (cr_ray(c, ox, oy, oz, d, 26 * 4096, h)) col = cr_pix(c, ox, oy, oz, d, h);
        else col = mix(0x3C9BFF, 0xBFE4FF, (j * 255 / CRH_R + (d[2] < 0 ? 90 : 0)) > 255 ? 255 : j * 255 / CRH_R + (d[2] < 0 ? 90 : 0));
        rect(vx0 + i * 4, vy0 + j * 4, 4, 4, col);
    }
}
static int kk(int c, int lat, int cyr) { return c == lat || c == lat - 32 || c == cyr || c == cyr - 32; }

/* ================= Лабиринт 3D (рейкастинг, целые числа) ================= */
#define MVW 400
#define MVH 250
static const char *const MMAP[16] = {
"################", "#..G.....#.....#", "#.##.###.#.###.#", "#.#..#G#...#...#", "#.#.##.#####.###", "#...#........G.#", "###.#.######.#.#", "#G..#.#....#.#.#",
"#.###.#.##.#.#.#", "#.....#..#.#...#", "#.#####G.#.###.#", "#.#....#.#.....#", "#.#.##.#.#####.#", "#...#G.#.....#.#", "###.#..####.G#E#", "################" };
static int sin_d(int a) {
    a %= 360; if (a < 0) a += 360;
    int neg = a > 180, d = neg ? a - 180 : a, q = d * (180 - d);
    int v = 4 * q * 256 / (40500 - q);
    return neg ? -v : v;
}
static int cos_d(int a) { return sin_d(a + 90); }
static int mz_cell(const MazeSt *m, int x, int y) {
    if (x < 0 || y < 0 || x >= 16 || y >= 16) return 1;
    char c = MMAP[y][x];
    if (c == 'E') return m->open ? 0 : 4;
    return c == '#' ? 1 + (x + y) % 3 : 0;
}
static void maze_new(MazeSt *m) {
    m->px = 1536; m->py = 1536; m->ang = 0; m->gems = 0; m->total = 0; m->won = 0; m->open = 0; m->t0 = now_ms; m->tend = 0;
    for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) if (MMAP[y][x] == 'G' && m->total < 12) {
        m->gx[m->total] = x * 1024 + 512; m->gy[m->total] = y * 1024 + 512; m->ga[m->total] = 1; m->total++;
    }
    m->px = 1024 + 512; m->py = 1024 + 512;
}
static void maze_move(MazeSt *m, int fx, int fy) {
    int nx = m->px + fx, ny = m->py + fy;
    if (!mz_cell(m, (nx + (fx > 0 ? 220 : -220)) >> 10, m->py >> 10) && !mz_cell(m, (nx + (fx > 0 ? 220 : -220)) >> 10, (m->py + 220) >> 10) && !mz_cell(m, (nx + (fx > 0 ? 220 : -220)) >> 10, (m->py - 220) >> 10)) m->px = nx;
    if (!mz_cell(m, m->px >> 10, (ny + (fy > 0 ? 220 : -220)) >> 10) && !mz_cell(m, (m->px + 220) >> 10, (ny + (fy > 0 ? 220 : -220)) >> 10) && !mz_cell(m, (m->px - 220) >> 10, (ny + (fy > 0 ? 220 : -220)) >> 10)) m->py = ny;
    for (int i = 0; i < m->total; i++) if (m->ga[i]) {
        int dx = m->gx[i] - m->px, dy = m->gy[i] - m->py;
        if (dx * dx + dy * dy < 420 * 420) { m->ga[i] = 0; m->gems++; snd_play(1); if (m->gems == m->total) { m->open = 1; snd_play(3); } }
    }
    if (m->open && !m->won && MMAP[m->py >> 10][m->px >> 10] == 'E') { m->won = 1; m->tend = now_ms; snd_play(3); }
}
static void maze_key(MazeSt *m, int c) {
    if (c == 'n' || c == 'N') { maze_new(m); return; }
    if (m->won) return;
    int cs = cos_d(m->ang), sn = sin_d(m->ang);
    if (c == 'w' || c == 'W' || c == K_UP || c == 0x446 || c == 0x426) maze_move(m, cs * 120 / 256, sn * 120 / 256);
    else if (c == 's' || c == 'S' || c == K_DOWN || c == 0x44B || c == 0x42B) maze_move(m, -cs * 120 / 256, -sn * 120 / 256);
    else if (c == 'a' || c == 'A' || c == K_LEFT || c == 0x444 || c == 0x424) m->ang -= 6;
    else if (c == 'd' || c == 'D' || c == K_RIGHT || c == 0x432 || c == 0x412) m->ang += 6;
    else if (c == 'q' || c == 'Q' || c == 0x439) maze_move(m, sn * 100 / 256, -cs * 100 / 256);
    else if (c == 'e' || c == 'E' || c == 0x443) maze_move(m, -sn * 100 / 256, cs * 100 / 256);
    m->ang %= 360; if (m->ang < 0) m->ang += 360;
}
static void mz_vseg(int vx, int vy, int x, int ya, int yb, u32 col) {
    if (ya < 0) ya = 0; if (yb > MVH) yb = MVH;
    if (yb > ya) rect(vx + x, vy + ya, 2, yb - ya, col);
}
static void maze_draw(const MazeSt *m, int vx, int vy) {
    static const u32 WC[5] = { 0, 0xB5533C, 0x4F7CC4, 0x6FA86A, 0xE0B040 };
    int zb[MVW / 2];
    int cs = cos_d(m->ang), sn = sin_d(m->ang);
    for (int r = 0; r < MVH / 2; r += 5) rect(vx, vy + r, MVW, 5, mix(0x1A1E3A, 0x4A5290, r * 255 / (MVH / 2)));
    for (int r = 0; r < MVH / 2; r += 5) rect(vx, vy + MVH / 2 + r, MVW, 5, mix(0x2A2620, 0x6E6454, 255 - r * 255 / (MVH / 2)));
    for (int col = 0; col < MVW / 2; col++) {
        int cam = col * 512 / (MVW / 2) - 256;
        int rdx = cs + (((sn * cam) >> 8) * 148 >> 8), rdy = sn - (((cs * cam) >> 8) * 148 >> 8);
        int mx_ = m->px >> 10, my_ = m->py >> 10, ax = rdx < 0 ? -rdx : rdx, ay = rdy < 0 ? -rdy : rdy;
        int ddx = ax ? 262144 / ax : 1 << 28, ddy = ay ? 262144 / ay : 1 << 28;
        int sdx = ax ? (rdx < 0 ? (m->px & 1023) * 256 / ax : (1024 - (m->px & 1023)) * 256 / ax) : 1 << 28;
        int sdy = ay ? (rdy < 0 ? (m->py & 1023) * 256 / ay : (1024 - (m->py & 1023)) * 256 / ay) : 1 << 28;
        int side = 0, hit = 0;
        for (int it = 0; it < 40 && !hit; it++) {
            if (sdx < sdy) { sdx += ddx; mx_ += rdx < 0 ? -1 : 1; side = 0; } else { sdy += ddy; my_ += rdy < 0 ? -1 : 1; side = 1; }
            hit = mz_cell(m, mx_, my_);
        }
        int perp = side == 0 ? sdx - ddx : sdy - ddy; if (perp < 80) perp = 80;
        zb[col] = perp;
        int h = MVH * 1024 / perp, y0 = MVH / 2 - h / 2;
        int wy = side == 0 ? m->py + perp * rdy / 256 : m->px + perp * rdx / 256, tx = (wy & 1023) >> 6;
        int dark = perp * 255 / (13 * 1024); if (dark > 215) dark = 215; if (side) dark += (255 - dark) / 4;
        u32 base = hit == 4 && ((now_ms / 200) & 1) ? 0xFFE070 : WC[hit], mort = mix(base, 0x000000, 110);
        for (int b = 0; b < 4; b++) {
            int ys = y0 + b * h / 4, ye = y0 + (b + 1) * h / 4;
            int vm = ((tx + (b & 1) * 8) & 15) == 0;
            mz_vseg(vx, vy, col * 2, ys, ye, mix(vm ? mort : base, 0x0A0A14, dark));
            mz_vseg(vx, vy, col * 2, ys, ys + (h >= 48 ? h / 48 : 1), mix(mort, 0x0A0A14, dark));
        }
    }
    /* кристаллы-спрайты, от дальних к ближним */
    int ord[12], dep[12], n = 0;
    for (int i = 0; i < m->total; i++) if (m->ga[i]) {
        int dx = m->gx[i] - m->px, dy = m->gy[i] - m->py, d = (dx * cs + dy * sn) >> 8;
        if (d < 120) continue;
        int k = n++; ord[k] = i; dep[k] = d;
        while (k > 0 && dep[k - 1] < dep[k]) { int t = dep[k]; dep[k] = dep[k - 1]; dep[k - 1] = t; t = ord[k]; ord[k] = ord[k - 1]; ord[k - 1] = t; k--; }
    }
    for (int q = 0; q < n; q++) {
        int i = ord[q], d = dep[q], dx = m->gx[i] - m->px, dy = m->gy[i] - m->py;
        int lat = (dx * sn - dy * cs) >> 8;
        int scx = MVW / 2 + (lat * 256 / 148) * (MVW / 2) / d, sz = MVH * 1024 / d / 3;
        int bob = sin_d((int)(now_ms / 6) % 360) * sz / 2048;
        int dark = d * 255 / (13 * 1024); if (dark > 200) dark = 200;
        for (int x = scx - sz / 2; x < scx + sz / 2; x += 2) {
            int col = x / 2; if (x < 0 || col >= MVW / 2 || zb[col] < d) continue;
            int u = (x - scx) * 2 * 256 / sz; if (u < 0) u = -u;
            int hh = sz * (256 - u) / 512;
            mz_vseg(vx, vy, col * 2, MVH / 2 + sz / 4 + bob - hh, MVH / 2 + sz / 4 + bob + hh, mix(u < 90 ? 0xB8F6FF : 0x35C8F0, 0x0A0A14, dark));
        }
    }
}

/* ================= Память ================= */
static void mem_new(MemSt *m) {
    rng ^= now_ms * 2654435761u;
    for (int i = 0; i < 16; i++) { m->c[i] = (u8)(i / 2); m->st[i] = 0; }
    for (int i = 15; i > 0; i--) { int j = (int)(rnd() % (u32)(i + 1)); u8 t = m->c[i]; m->c[i] = m->c[j]; m->c[j] = t; }
    m->first = -1; m->moves = 0; m->done = 0; m->lock = 0; m->until = 0;
}
static void mem_click(MemSt *m, int i) {
    if (m->lock || i < 0 || i > 15 || m->st[i]) return;
    m->st[i] = 1; snd_play(0);
    if (m->first < 0) { m->first = i; return; }
    m->moves++;
    if (m->c[m->first] == m->c[i]) { m->st[m->first] = m->st[i] = 2; m->done++; m->first = -1; snd_play(1); }
    else { m->lock = 1; m->until = now_ms + 700; }
}

/* ================= Пинг-понг ================= */
#define PGW 400
#define PGH 260
static void pong_serve(PongSt *g, int dir) {
    g->bx = PGW / 2; g->by = PGH / 2; g->vx = 4 * dir; g->vy = (int)(rnd() % 5) - 2; if (!g->vy) g->vy = 1;
}
static void pong_new(PongSt *g) { rng ^= now_ms * 2654435761u; g->py = g->ay = PGH / 2 - 25; g->sc = g->sa = 0; g->over = 0; g->last = now_ms; pong_serve(g, 1); }
static void pong_step(PongSt *g) {
    if (g->over) return;
    g->bx += g->vx; g->by += g->vy;
    if (g->by < 4) { g->by = 4; g->vy = -g->vy; }
    if (g->by > PGH - 4) { g->by = PGH - 4; g->vy = -g->vy; }
    if (g->vx < 0 && g->bx <= 22 && g->bx >= 8 && g->by >= g->py - 4 && g->by <= g->py + 54) {
        g->vx = -g->vx; if (g->vx < 9) g->vx++; g->vy += (g->by - (g->py + 25)) / 8; g->bx = 23; snd_play(0);
    }
    if (g->vx > 0 && g->bx >= PGW - 22 && g->bx <= PGW - 8 && g->by >= g->ay - 4 && g->by <= g->ay + 54) {
        g->vx = -g->vx; g->vy += (g->by - (g->ay + 25)) / 8; g->bx = PGW - 23; snd_play(0);
    }
    if (g->vy > 7) g->vy = 7; if (g->vy < -7) g->vy = -7;
    int t = g->by - 25;
    if (g->vx > 0 || g->bx > PGW / 2) { if (g->ay < t - 4) g->ay += 3; else if (g->ay > t + 4) g->ay -= 3; }
    if (g->ay < 0) g->ay = 0; if (g->ay > PGH - 50) g->ay = PGH - 50;
    if (g->bx < -6) { g->sa++; snd_play(5); pong_serve(g, 1); }
    else if (g->bx > PGW + 6) { g->sc++; snd_play(1); pong_serve(g, -1); }
    if (g->sc >= 7 || g->sa >= 7) g->over = 1;
}
static void g48_spawn(G48 *g) {
    int e[16], n = 0;
    for (int i = 0; i < 16; i++) if (!g->b[i]) e[n++] = i;
    if (n) g->b[e[rnd() % (u32)n]] = (rnd() % 10) ? 2 : 4;
}
static void g48_new(G48 *g) { for (int i = 0; i < 16; i++) g->b[i] = 0; g->score = 0; g->over = 0; g48_spawn(g); g48_spawn(g); }
static void g48_move(G48 *g, int dir) {          /* 0 влево, 1 вправо, 2 вверх, 3 вниз */
    int moved = 0;
    if (g->over) return;
    for (int l = 0; l < 4; l++) {
        int idx[4]; u16 v[4], o[4] = { 0, 0, 0, 0 }; int n = 0, m = 0;
        for (int k = 0; k < 4; k++) { int r, c; if (dir < 2) { r = l; c = dir == 0 ? k : 3 - k; } else { c = l; r = dir == 2 ? k : 3 - k; } idx[k] = r * 4 + c; }
        for (int k = 0; k < 4; k++) if (g->b[idx[k]]) v[n++] = g->b[idx[k]];
        for (int k = 0; k < n; k++) {
            if (k + 1 < n && v[k] == v[k + 1]) { o[m++] = (u16)(v[k] * 2); g->score += v[k] * 2; k++; } else o[m++] = v[k];
        }
        for (int k = 0; k < 4; k++) if (g->b[idx[k]] != o[k]) { moved = 1; g->b[idx[k]] = o[k]; }
    }
    if (moved) g48_spawn(g);
    int can = 0;
    for (int i = 0; i < 16; i++) { if (!g->b[i]) can = 1; if (i % 4 < 3 && g->b[i] == g->b[i + 1]) can = 1; if (i < 12 && g->b[i] == g->b[i + 4]) can = 1; }
    g->over = !can;
}
static void toggle_max(Win *w) {
    if (w->max) { w->x = w->rx; w->y = w->ry; w->w = w->rw; w->h = w->rh; w->max = 0; }
    else { w->rx = w->x; w->ry = w->y; w->rw = w->w; w->rh = w->h; w->x = RAILR; w->y = MBAR_H; w->w = SW - RAILR; w->h = DOCK_Y - MBAR_H; w->max = 1; }
}
static void client_rect(const Win *w, int *cx, int *cy, int *cw, int *ch) {
    *cx = w->x + BORDER; *cy = w->y + BORDER + TITLE_H + 1;
    *cw = w->w - 2 * BORDER; *ch = w->h - 2 * BORDER - TITLE_H - 1;
}
static int in(int x, int y, int rx, int ry, int rw, int rh) { return x >= rx && x < rx + rw && y >= ry && y < ry + rh; }

/* «светофор»: 0 закрыть, 1 свернуть, 2 развернуть; центр кнопки */
static int tl_bx(const Win *w, int which) { return w->x + w->w / 2 - 39 + which * 28; }
static int tl_hit(const Win *w, int px_, int py_) {
    for (int b = 0; b < 3; b++) if (in(px_, py_, tl_bx(w, b), w->y + 6, 24, 18)) return b;
    return -1;
}

/* ================= иконки ================= */
static void draw_win_logo(int x, int y, int s, u32 c);
/* логотип-фото: билинейное масштабирование 128x128 с альфой */
static void logo(int x, int y, int sz) {
    if (sz < 4) return;
    for (int j = 0; j < sz; j++) {
        int V = ((2 * j + 1) * 128 * 128) / sz - 128, y0 = V >> 8, fy = V & 255;
        for (int i = 0; i < sz; i++) {
            int U = ((2 * i + 1) * 128 * 128) / sz - 128, x0 = U >> 8, fx = U & 255;
            int sa = 0, sr = 0, sg = 0, sb = 0;
            for (int q = 0; q < 4; q++) {
                int xx = x0 + (q & 1), yy = y0 + (q >> 1);
                xx = xx < 0 ? 0 : xx > 127 ? 127 : xx; yy = yy < 0 ? 0 : yy > 127 ? 127 : yy;
                int w = ((q & 1 ? fx : 256 - fx) * (q >> 1 ? fy : 256 - fy)) >> 8;
                int al = (LGALP[yy * 32 + (xx >> 2)] >> ((xx & 3) * 2)) & 3; al *= 85;
                u8 pv = LGPIX[yy * 64 + (xx >> 1)]; int ci = (xx & 1) ? pv >> 4 : pv & 15;
                u32 c = LGPAL[ci < 15 ? ci : 14]; int wa = w * al;
                sa += wa; sr += wa * (int)(c >> 16 & 255); sg += wa * (int)(c >> 8 & 255); sb += wa * (int)(c & 255);
            }
            int A = sa >> 8; if (A <= 2) continue; if (A > 255) A = 255;
            u32 col = ((u32)(sr / sa) << 16) | ((u32)(sg / sa) << 8) | (u32)(sb / sa);
            if (A >= 250) px(x + i, y + j, col); else pxa(x + i, y + j, col, A);
        }
    }
}
static void avatar(int x, int y, int sz, int r) { (void)r; logo(x, y, sz); }
/* ================= LastepOS 1.0: новые приложения ================= */
static int fps_cnt, fps_cur, fps_hist[60]; static u32 fps_t0;
static void gm_clear(GmSt *g) { u8 *p = (u8 *)g; for (u32 i = 0; i < sizeof(GmSt); i++) p[i] = 0; }
/* ---- Тетрис ---- */
static const u16 TT_M[7][4] = { { 0x0F00, 0x2222, 0x00F0, 0x4444 }, { 0x6600, 0x6600, 0x6600, 0x6600 }, { 0x4E00, 0x4640, 0x0E40, 0x4C40 }, { 0x6C00, 0x4620, 0x06C0, 0x8C40 },
                                { 0xC600, 0x2640, 0x0C60, 0x4C80 }, { 0x8E00, 0x6440, 0x0E20, 0x44C0 }, { 0x2E00, 0x4460, 0x0E80, 0xC440 } };
static const u32 TT_C[8] = { 0x0D0E17, 0x3EE0F0, 0xF0D030, 0xB45CF0, 0x4CD964, 0xF04C4C, 0x4C7CF0, 0xF09A3C };
static int tt_cell(int p, int r, int k) { return (TT_M[p][r & 3] >> (15 - k)) & 1; }
static int tt_ok(GmSt *g, int p, int r, int x, int y) {
    for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) if (tt_cell(p, r, i * 4 + j)) {
        int bx = x + j, by = y + i; if (bx < 0 || bx >= 10 || by >= 20) return 0; if (by >= 0 && g->b[by * 10 + bx]) return 0; }
    return 1;
}
static void tt_spawn(GmSt *g) {
    g->a[0] = g->a[4]; g->a[4] = (int)(rnd() % 7); g->a[1] = 0; g->a[2] = 3; g->a[3] = -1;
    if (!tt_ok(g, g->a[0], 0, 3, 0)) { g->over = 1; if (g->score > g->best) g->best = g->score; snd_play(9); }
}
static void tt_new(GmSt *g) { int b = g->best; gm_clear(g); g->best = b; g->a[4] = (int)(rnd() % 7); g->a[6] = 1; tt_spawn(g); g->last = now_ms; }
static void tt_lock(GmSt *g) {
    int p = g->a[0], r = g->a[1], x = g->a[2], y = g->a[3];
    for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) if (tt_cell(p, r, i * 4 + j)) { int bx = x + j, by = y + i; if (by >= 0 && by < 20 && bx >= 0 && bx < 10) g->b[by * 10 + bx] = (u8)(p + 1); }
    int n = 0;
    for (int yy = 19; yy >= 0; yy--) {
        int full = 1; for (int xx = 0; xx < 10; xx++) if (!g->b[yy * 10 + xx]) { full = 0; break; }
        if (full) { for (int y2 = yy; y2 > 0; y2--) for (int xx = 0; xx < 10; xx++) g->b[y2 * 10 + xx] = g->b[(y2 - 1) * 10 + xx]; for (int xx = 0; xx < 10; xx++) g->b[xx] = 0; n++; yy++; }
    }
    static const int PTS[5] = { 0, 100, 300, 500, 800 };
    if (n) { g->score += PTS[n] * g->a[6]; g->a[5] += n; g->a[6] = 1 + g->a[5] / 10; snd_play(8); } else snd_play(11);
    tt_spawn(g);
}
static void tt_step(GmSt *g) { if (tt_ok(g, g->a[0], g->a[1], g->a[2], g->a[3] + 1)) g->a[3]++; else tt_lock(g); }
static void tt_key(GmSt *g, u16 c) {
    if (c == 'n' || c == 'N' || c == 0x442 || c == 0x422) { tt_new(g); return; }
    if (c == 'p' || c == 'P' || c == 0x437 || c == 0x417) { g->a[8] ^= 1; return; }
    if (g->over || g->a[8]) return;
    if ((c == K_LEFT || c == 'a' || c == 'A' || c == 0x444 || c == 0x424) && tt_ok(g, g->a[0], g->a[1], g->a[2] - 1, g->a[3])) g->a[2]--;
    else if ((c == K_RIGHT || c == 'd' || c == 'D' || c == 0x432 || c == 0x412) && tt_ok(g, g->a[0], g->a[1], g->a[2] + 1, g->a[3])) g->a[2]++;
    else if (c == K_UP || c == 'w' || c == 'W' || c == 0x446 || c == 0x426) { int r = (g->a[1] + 1) & 3; if (tt_ok(g, g->a[0], r, g->a[2], g->a[3])) { g->a[1] = r; snd_play(0); } else if (tt_ok(g, g->a[0], r, g->a[2] - 1, g->a[3])) { g->a[1] = r; g->a[2]--; } else if (tt_ok(g, g->a[0], r, g->a[2] + 1, g->a[3])) { g->a[1] = r; g->a[2]++; } }
    else if (c == K_DOWN || c == 's' || c == 'S' || c == 0x44B || c == 0x42B) { tt_step(g); g->score++; g->last = now_ms; }
    else if (c == ' ') { while (tt_ok(g, g->a[0], g->a[1], g->a[2], g->a[3] + 1)) { g->a[3]++; g->score += 2; } tt_lock(g); g->last = now_ms; }
}
static void tt_tick(GmSt *g, u32 ms) {
    if (g->over || g->a[8]) { g->last = ms; return; }
    int iv = 620 - g->a[6] * 50; if (iv < 90) iv = 90;
    int n = 0; while (ms - g->last >= (u32)iv && n < 3 && !g->over) { g->last += (u32)iv; tt_step(g); n++; }
    if (ms - g->last > 1000) g->last = ms; dirty = 1;
}
static void tt_draw(GmSt *g, int cx, int cy, int cw, int ch) {
    (void)cw; (void)ch; int fx = cx + 14, fy = cy + 14, C = 18; char b[16];
    rrect(fx - 4, fy - 4, 10 * C + 8, 20 * C + 8, 8, 0x0D0E17, 255); rring(fx - 4, fy - 4, 10 * C + 8, 20 * C + 8, 8, C_BORDER, 255);
    for (int y = 0; y < 20; y++) for (int x = 0; x < 10; x++) {
        int v = g->b[y * 10 + x];
        if (v) { rrect(fx + x * C, fy + y * C, C - 1, C - 1, 4, TT_C[v], 255); recta(fx + x * C + 2, fy + y * C + 2, C - 5, 3, 0xFFFFFF, 70); }
        else if ((x + y) & 1) recta(fx + x * C, fy + y * C, C, C, 0xFFFFFF, 6);
    }
    if (!g->over) {
        int gy = g->a[3]; while (tt_ok(g, g->a[0], g->a[1], g->a[2], gy + 1)) gy++;
        for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) if (tt_cell(g->a[0], g->a[1], i * 4 + j)) {
            int bx = g->a[2] + j, by = g->a[3] + i, gyy = gy + i;
            if (gyy >= 0) rring(fx + bx * C, fy + gyy * C, C - 1, C - 1, 4, TT_C[g->a[0] + 1], 110);
            if (by >= 0) { rrect(fx + bx * C, fy + by * C, C - 1, C - 1, 4, TT_C[g->a[0] + 1], 255); recta(fx + bx * C + 2, fy + by * C + 2, C - 5, 3, 0xFFFFFF, 90); } }
    }
    int px = fx + 10 * C + 24;
    textb(px, fy, "Счёт", C_DIM); itoa_(g->score, b); textb(px, fy + 20, b, C_TEXT);
    textb(px, fy + 54, "Линии", C_DIM); itoa_(g->a[5], b); textb(px, fy + 74, b, C_TEXT);
    textb(px, fy + 108, "Уровень", C_DIM); itoa_(g->a[6], b); textb(px, fy + 128, b, C_TEXT);
    textb(px, fy + 162, "Далее", C_DIM);
    for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) if (tt_cell(g->a[4], 0, i * 4 + j)) rrect(px + j * 14, fy + 188 + i * 14, 13, 13, 3, TT_C[g->a[4] + 1], 255);
    text(px, fy + 262, "Стрелки: ход", C_DIM); text(px, fy + 282, "Пробел: сброс", C_DIM); text(px, fy + 302, "P: пауза", C_DIM);
    if (g->over || g->a[8]) { rrect(fx, fy + 150, 10 * C, 60, 12, 0x000000, 200); text_c(fx, fy + 158, 10 * C, g->over ? "Игра окончена" : "Пауза", 0xFFFFFF); text_c(fx, fy + 182, 10 * C, "N - заново", 0xC8CCE8); }
}
/* ---- Арканоид ---- */
#define BKW 360
#define BKH 300
static void bk_level(GmSt *g) { for (int i = 0; i < 60; i++) g->b[i] = (u8)(1 + (i / 10) % 4 + ((g->a[7] > 1 && (i * 7 + g->a[7]) % 9 == 0) ? 1 : 0)); g->a[6] = 0; g->a[1] = (BKW / 2) << 4; g->a[2] = (BKH - 30) << 4; g->a[3] = 0; g->a[4] = 0; }
static void bk_new(GmSt *g) { int b = g->best; gm_clear(g); g->best = b; g->a[0] = BKW / 2; g->a[5] = 3; g->a[7] = 1; bk_level(g); g->last = now_ms; }
static void bk_launch(GmSt *g) { if (g->a[6] || g->over) { if (g->over) bk_new(g); return; } g->a[6] = 1; int s = 56 + g->a[7] * 6; g->a[3] = (rnd() & 1 ? s : -s) / 2; g->a[4] = -s; snd_play(1); }
static void bk_tick(GmSt *g, u32 ms, int mxl) {
    if (mxl >= 0) { g->a[0] = mxl < 32 ? 32 : mxl > BKW - 32 ? BKW - 32 : mxl; }
    int n = 0;
    while (ms - g->last >= 16 && n < 4) { g->last += 16; n++;
        if (g->over) continue;
        if (!g->a[6]) { g->a[1] = g->a[0] << 4; g->a[2] = (BKH - 30) << 4; continue; }
        g->a[1] += g->a[3]; g->a[2] += g->a[4]; int bx = g->a[1] >> 4, by = g->a[2] >> 4;
        if (bx < 5) { g->a[1] = 5 << 4; g->a[3] = -g->a[3]; snd_play(0); } if (bx > BKW - 5) { g->a[1] = (BKW - 5) << 4; g->a[3] = -g->a[3]; snd_play(0); }
        if (by < 5) { g->a[2] = 5 << 4; g->a[4] = -g->a[4]; snd_play(0); }
        if (g->a[4] > 0 && by >= BKH - 22 && by <= BKH - 10 && bx >= g->a[0] - 36 && bx <= g->a[0] + 36) {
            int off = bx - g->a[0], s = 56 + g->a[7] * 6; g->a[3] = off * s / 40; g->a[4] = -(s - (off < 0 ? -off : off) / 3); if (g->a[4] > -24) g->a[4] = -24; g->a[2] = (BKH - 23) << 4; snd_play(0);
        }
        if (by >= 30 && by < 30 + 6 * 16 && bx >= 0 && bx < BKW) {
            int cxi = bx / 36, cyi = (by - 30) / 16, k = cyi * 10 + cxi;
            if (cxi < 10 && cyi < 6 && g->b[k]) { g->b[k]--; g->score += 10; g->a[4] = -g->a[4]; snd_play(g->b[k] ? 0 : 1);
                int left = 0; for (int i = 0; i < 60; i++) left += g->b[i];
                if (!left) { g->a[7]++; g->score += 100; bk_level(g); snd_play(10); } }
        }
        if (by > BKH + 8) { g->a[5]--; g->a[6] = 0; snd_play(5); if (g->a[5] <= 0) { g->over = 1; if (g->score > g->best) g->best = g->score; snd_play(9); } }
    }
    if (ms - g->last > 200) g->last = ms; dirty = 1;
}
static void bk_draw(GmSt *g, int cx, int cy, int cw, int ch) {
    (void)ch; char b[16]; int fx = cx + (cw - BKW) / 2, fy = cy + 38;
    textb(cx + 14, cy + 10, "Счёт", C_DIM); itoa_(g->score, b); textb(cx + 62, cy + 10, b, C_TEXT);
    text(cx + cw / 2 - 40, cy + 10, "Уровень ", C_DIM); itoa_(g->a[7], b); textb(cx + cw / 2 + 24, cy + 10, b, C_TEXT);
    for (int i = 0; i < g->a[5]; i++) disc(cx + cw - 24 - i * 20, cy + 19, 6, 0xFF5C7A, 255);
    rrect(fx, fy, BKW, BKH, 8, 0x0D0E17, 255); rring(fx, fy, BKW, BKH, 8, C_BORDER, 255);
    static const u32 BC2[6] = { 0, 0x4C7CF0, 0x4CD964, 0xF0D030, 0xF04C4C, 0xB45CF0 };
    for (int i = 0; i < 60; i++) if (g->b[i]) { int bx = fx + (i % 10) * 36 + 1, by = fy + 30 + (i / 10) * 16 + 1; rrect(bx, by, 34, 14, 4, BC2[g->b[i] > 5 ? 5 : g->b[i]], 255); recta(bx + 2, by + 2, 30, 3, 0xFFFFFF, 70); }
    rrect(fx + g->a[0] - 36, fy + BKH - 18, 72, 9, 4, C_ACC, 255); recta(fx + g->a[0] - 32, fy + BKH - 17, 64, 2, 0xFFFFFF, 90);
    disc(fx + (g->a[1] >> 4), fy + (g->a[2] >> 4), 5, 0xFFFFFF, 255);
    if (g->over) { rrect(fx + 80, fy + 120, 200, 60, 12, 0x000000, 210); text_c(fx + 80, fy + 128, 200, "Игра окончена", 0xFFFFFF); text_c(fx + 80, fy + 152, 200, "Пробел - заново", 0xC8CCE8); }
    else if (!g->a[6]) text_c(fx, fy + BKH - 60, BKW, "Клик или пробел - запуск, мышь двигает ракетку", C_DIM);
}
/* ---- Flappy Cat ---- */
#define FW 300
#define FH 360
static void fl_new(GmSt *g) { int b = g->best; gm_clear(g); g->best = b; g->a[0] = (FH / 2) << 4; for (int i = 0; i < 3; i++) { g->a[2 + i * 2] = FW + 40 + i * 160; g->a[3 + i * 2] = 80 + (int)(rnd() % 160); } g->last = now_ms; }
static void fl_flap(GmSt *g) { if (g->over) { fl_new(g); return; } g->a[10] = 1; g->a[1] = -112; snd_play(0); }
static void fl_tick(GmSt *g, u32 ms) {
    int n = 0;
    while (ms - g->last >= 20 && n < 4) { g->last += 20; n++;
        if (g->over) continue;
        g->a[11]++;
        if (!g->a[10]) { g->a[0] = ((FH / 2) << 4) + (int)(sin_d((g->a[11] * 9) % 360) * 5 / 4); continue; }
        g->a[1] += 8; if (g->a[1] > 150) g->a[1] = 150; g->a[0] += g->a[1]; int y = g->a[0] >> 4;
        for (int i = 0; i < 3; i++) {
            g->a[2 + i * 2] -= 3;
            if (g->a[2 + i * 2] < -50) { int m = g->a[2]; for (int k = 1; k < 3; k++) if (g->a[2 + k * 2] > m) m = g->a[2 + k * 2]; g->a[2 + i * 2] = m + 160; g->a[3 + i * 2] = 80 + (int)(rnd() % 160); }
            int px = g->a[2 + i * 2], gy = g->a[3 + i * 2];
            if (px + 50 >= 60 && px <= 100 && (y - 12 < gy - 50 || y + 12 > gy + 50)) { g->over = 1; if (g->score > g->best) g->best = g->score; snd_play(9); }
            if (px + 50 == 61 || px + 50 == 60 || px + 50 == 62) { if (!(g->a[12 + i])) { g->a[12 + i] = 1; g->score++; snd_play(1); } } else if (px > 200) g->a[12 + i] = 0;
        }
        if (y > FH - 12 || y < 0) { g->over = 1; if (g->score > g->best) g->best = g->score; snd_play(9); }
    }
    if (ms - g->last > 200) g->last = ms; dirty = 1;
}
static void fl_draw(GmSt *g, int cx, int cy, int cw, int ch) {
    (void)ch; int fx = cx + (cw - FW) / 2, fy = cy + 38; char b[16];
    textb(cx + 14, cy + 10, "Счёт", C_DIM); itoa_(g->score, b); textb(cx + 62, cy + 10, b, C_TEXT); text_r(cx + cw - 14, cy + 10, "рекорд ", C_DIM); itoa_(g->best, b); textb(cx + cw - 14 - twb(b) - 56, cy + 10, b, C_TEXT);
    set_clip(fx, fy, fx + FW, fy + FH);
    rect(fx, fy, FW, FH, 0x7EC8FF); for (int i = 0; i < FH / 2; i++) rect(fx, fy + i * 2, FW, 2, mix(0x4AA8F0, 0xD8F0FF, i * 255 / (FH / 2)));
    disc(fx + 240, fy + 60, 22, 0xFFF3B0, 255);
    for (int i = 0; i < 3; i++) { int px = fx + g->a[2 + i * 2], gy = fy + g->a[3 + i * 2];
        rect(px, fy, 50, gy - 50 - 0, 0x3FAE5A); rect(px - 4, gy - 50 - 14, 58, 14, 0x2E8B46); rect(px, gy + 50, 50, fy + FH - gy - 50, 0x3FAE5A); rect(px - 4, gy + 50, 58, 14, 0x2E8B46);
        recta(px + 6, fy, 6, gy - 64, 0xFFFFFF, 60); recta(px + 6, gy + 64, 6, fy + FH - gy - 64, 0xFFFFFF, 60); }
    rect(fx, fy + FH - 12, FW, 12, 0xC8A064); rect(fx, fy + FH - 12, FW, 3, 0x5DBB3A);
    { int y = g->a[0] >> 4; logo(fx + 48, fy + y - 16, 34); }
    set_clip(cx, cy, cx + cw, cy + ch);
    if (!g->a[10] && !g->over) text_c(fx, fy + 220, FW, "Пробел или клик - взмах", 0xFFFFFF);
    if (g->over) { rrect(fx + 50, fy + 130, 200, 60, 12, 0x000000, 210); text_c(fx + 50, fy + 138, 200, "Кот разбился", 0xFFFFFF); text_c(fx + 50, fy + 162, 200, "Пробел - заново", 0xC8CCE8); }
}
/* ---- Таймер ---- */
static void tm_fmt(u32 ms, char *o, int cs) {
    u32 s = ms / 1000, m = s / 60; s %= 60; int k = 0; if (m > 99) m = 99;
    o[k++] = '0' + m / 10; o[k++] = '0' + m % 10; o[k++] = ':'; o[k++] = '0' + s / 10; o[k++] = '0' + s % 10;
    if (cs) { u32 h = (ms % 1000) / 10; o[k++] = '.'; o[k++] = '0' + h / 10; o[k++] = '0' + h % 10; } o[k] = 0;
}
static u32 tm_elapsed(GmSt *g) { return g->u[0] + (g->a[1] ? now_ms - g->u[1] : 0); }
static u32 tm_left(GmSt *g) { if (!g->a[5]) return g->u[3]; return g->u[2] > now_ms ? g->u[2] - now_ms : 0; }
static void tm_new(GmSt *g) { gm_clear(g); g->u[3] = 5 * 60000; }
static void tm_bg(GmSt *g) { if (g->a[5] && now_ms >= g->u[2]) { g->a[5] = 0; g->u[3] = 0; warn("Таймер завершён"); snd_play(12); dirty = 1; } }
static void tm_draw(GmSt *g, int cx, int cy, int cw, int ch) {
    (void)ch; char b[16];
    rrect(cx + 14, cy + 12, cw - 28, 34, 17, C_BTN, 255); rrect(cx + 16 + g->a[0] * ((cw - 32) / 2), cy + 14, (cw - 32) / 2, 30, 15, C_ACC, 255);
    text_c(cx + 16, cy + 21, (cw - 32) / 2, "Секундомер", g->a[0] ? C_TEXT : 0xFFFFFF); text_c(cx + 16 + (cw - 32) / 2, cy + 21, (cw - 32) / 2, "Таймер", g->a[0] ? 0xFFFFFF : C_TEXT);
    if (!g->a[0]) {
        tm_fmt(tm_elapsed(g), b, 1); textbig(cx + (cw - twbig(b)) / 2, cy + 72, b, C_TEXT);
        button(cx + 24, cy + 150, 130, 36, g->a[1] ? "Стоп" : "Старт", g->a[1], 1); button(cx + cw - 154, cy + 150, 130, 36, "Сброс", 0, 0);
        text_c(cx, cy + 204, cw, "Работает и в свёрнутом окне", C_DIM);
    } else {
        tm_fmt(tm_left(g), b, 0); textbig(cx + (cw - twbig(b)) / 2, cy + 72, b, g->a[5] ? C_ACC : C_TEXT);
        { u32 tot = g->u[3]; (void)tot; }
        button(cx + 24, cy + 128, 82, 28, "+1 мин", 0, 0); button(cx + 118, cy + 128, 82, 28, "+5 мин", 0, 0); button(cx + 212, cy + 128, 82, 28, "+10 мин", 0, 0);
        button(cx + 24, cy + 168, 130, 36, g->a[5] ? "Пауза" : "Старт", g->a[5], 1); button(cx + cw - 154, cy + 168, 130, 36, "Сброс", 0, 0);
    }
}
static void tm_click(GmSt *g, int lx, int ly, int cw) {
    if (ly >= 12 && ly < 46) { g->a[0] = lx < cw / 2 ? 0 : 1; snd_play(0); return; }
    if (!g->a[0]) {
        if (in(lx, ly, 24, 150, 130, 36)) { if (g->a[1]) { g->u[0] += now_ms - g->u[1]; g->a[1] = 0; } else { g->u[1] = now_ms; g->a[1] = 1; } snd_play(1); }
        else if (in(lx, ly, cw - 154, 150, 130, 36)) { g->u[0] = 0; g->a[1] = 0; snd_play(2); }
    } else {
        int add = in(lx, ly, 24, 128, 82, 28) ? 1 : in(lx, ly, 118, 128, 82, 28) ? 5 : in(lx, ly, 212, 128, 82, 28) ? 10 : 0;
        if (add) { if (g->a[5]) g->u[2] += (u32)add * 60000; else g->u[3] += (u32)add * 60000; snd_play(0); }
        else if (in(lx, ly, 24, 168, 130, 36)) { if (g->a[5]) { g->u[3] = tm_left(g); g->a[5] = 0; } else if (g->u[3]) { g->u[2] = now_ms + g->u[3]; g->a[5] = 1; } snd_play(1); }
        else if (in(lx, ly, cw - 154, 168, 130, 36)) { g->a[5] = 0; g->u[3] = 5 * 60000; snd_play(2); }
    }
    dirty = 1;
}
/* ---- Монитор ---- */
static int mon_users(void) { int n = 0; for (int i = 0; i < NUSERS; i++) if (users[i].used) n++; return n; }
static int mon_files(void) { int n = 0; for (int i = 0; i < NFILES; i++) if (fs[i].used) n++; return n; }
static void mon_draw(int cx, int cy, int cw, int ch) {
    (void)ch; char b[32], cpu[16]; plat_cpu(cpu); int k;
    rrect(cx + 14, cy + 12, cw - 28, 96, 14, C_FIELD, 255); rring(cx + 14, cy + 12, cw - 28, 96, 14, C_BORDER, 255);
    text(cx + 26, cy + 18, "Кадров в секунду (последняя минута)", C_DIM);
    int mx_ = 10; for (int i = 0; i < 60; i++) if (fps_hist[i] > mx_) mx_ = fps_hist[i];
    for (int i = 0; i < 60; i++) { int h = fps_hist[(fps_cur + i) % 60] * 52 / mx_; rrect(cx + 26 + i * ((cw - 52) / 60), cy + 98 - h, (cw - 52) / 60 - 1 > 2 ? (cw - 52) / 60 - 1 : 2, h < 2 ? 2 : h, 2, C_ACC, 220); }
    int y = cy + 124;
    const char *lbl[6] = { "Процессор", "Память", "Время работы", "Окна", "Файлы / пользователи", "Версия" };
    for (int i = 0; i < 6; i++) {
        text(cx + 20, y + i * 30, lbl[i], C_DIM); k = 0;
        if (i == 0) { const char *p = cpu; while (*p) b[k++] = *p++; }
        else if (i == 1) { k = itoa_(plat_ram_mb(), b); b[k++] = ' '; b[k++] = 'M'; b[k++] = 'B'; }
        else if (i == 2) { int s = (int)(now_ms / 1000); k = itoa_(s / 60, b); b[k++] = ' '; b[k++] = 'm'; b[k++] = ' '; k += itoa_(s % 60, b + k); b[k++] = ' '; b[k++] = 's'; }
        else if (i == 3) { int n = 0; for (int w = 0; w < MAXW; w++) if (wins[w].used) n++; k = itoa_(n, b); b[k++] = '/'; k += itoa_(MAXW, b + k); }
        else if (i == 4) { k = itoa_(mon_files(), b); b[k++] = ' '; b[k++] = '/'; b[k++] = ' '; k += itoa_(mon_users(), b + k); }
        else { const char *p = "LastepOS 1.0"; while (*p) b[k++] = *p++; }
        b[k] = 0; text_r(cx + cw - 20, y + i * 30, b, C_TEXT);
        if (i < 5) rect(cx + 20, y + i * 30 + 22, cw - 40, 1, C_SEP);
    }
}
static void draw_icon(int kind, int x, int y, int sz) {
    #define S(v) ((v) * sz / 32)
    u32 c0, c1;
    switch (kind) {
    case APP_TERM:  c0 = 0x3E4256; c1 = 0x12131B; break;
    case APP_FILES: c0 = 0x62C8FF; c1 = 0x1C74E8; break;
    case APP_NOTE:  c0 = 0xFFE866; c1 = 0xF5A800; break;
    case APP_CALC:  c0 = 0x666672; c1 = 0x22232A; break;
    case APP_PAINT: c0 = 0xD59BFF; c1 = 0x5F34E0; break;
    case APP_CLOCK: c0 = 0x2A2B34; c1 = 0x0E0F14; break;
    case APP_MINES: c0 = 0xC4C8D6; c1 = 0x727890; break;
    case APP_SNAKE: c0 = 0x86F07F; c1 = 0x14A046; break;
    case APP_TTT:   c0 = 0xFFA3B8; c1 = 0xEE3F66; break;
    case APP_TASKS: c0 = 0x5CEBCB; c1 = 0x0A9496; break;
    case APP_CAL:   c0 = 0xFFFFFF; c1 = 0xE8E8F0; break;
    case APP_WEB:   c0 = 0x86D2FF; c1 = 0x2060E6; break;
    case APP_SET:   c0 = 0xB4BACA; c1 = 0x565C70; break;
    case APP_PIANO: c0 = 0x545A88; c1 = 0x161828; break;
    case APP_2048:  c0 = 0xFFCB66; c1 = 0xEE8000; break;
    case APP_CRAFT: c0 = 0x9CE0FF; c1 = 0x3C84E0; break;
    case APP_MAZE:  c0 = 0x666EB0; c1 = 0x161A38; break;
    case APP_AI:    c0 = 0x8CF0C0; c1 = 0x3CC090; break;
    case APP_MEM:   c0 = 0xFF9BD8; c1 = 0x8F32E6; break;
    case APP_PONG:  c0 = 0x40467A; c1 = 0x0E0F1A; break;
    case APP_TETRIS: c0 = 0x5C6CFF; c1 = 0x1A1F66; break;
    case APP_BREAK: c0 = 0xFF8A5C; c1 = 0x7A1F66; break;
    case APP_FLAP:  c0 = 0x8AD8FF; c1 = 0x2E8BD8; break;
    case APP_TIMER: c0 = 0xFF9A6A; c1 = 0xE03A3A; break;
    case APP_MON:   c0 = 0x3A3F5C; c1 = 0x0E1020; break;
    default:        c0 = 0x62B0FF; c1 = 0x0A4CDC; break;
    }
    if (kind == APP_AI) { logo(x, y, sz); return; }
    int R = S(9);
    shadow(x, y + 1, sz, sz, R, 0);
    rrect_g(x, y, sz, sz, R, c0, c1, 255);
    switch (kind) {
    case APP_TERM:
        disc(x + S(7), y + S(7), S(1) + 1, 0xFF5F57, 255); disc(x + S(11), y + S(7), S(1) + 1, 0xFEBC2E, 255); disc(x + S(15), y + S(7), S(1) + 1, 0x28C840, 255);
        tline(x + S(7), y + S(14), x + S(13), y + S(19), 2, 0x7CFFB0); tline(x + S(13), y + S(19), x + S(7), y + S(24), 2, 0x7CFFB0);
        rect(x + S(16), y + S(24), S(9), 2, 0xFFFFFF); break;
    case APP_FILES:
        rrect(x + S(5), y + S(7), S(12), S(7), S(3), 0xFFFFFF, 190);
        rrect_g(x + S(5), y + S(10), S(22), S(16), S(3), 0xFFFFFF, 0xCFE4FF, 255);
        recta(x + S(7), y + S(12), S(18), 1, 0xFFFFFF, 255); break;
    case APP_NOTE:
        rrect(x + S(8), y + S(5), S(16), S(22), S(3), 0xFFFFFF, 255); rect(x + S(8), y + S(5), S(16), S(5), 0xE5342B);
        for (int i = 0; i < 3; i++) rect(x + S(11), y + S(14) + i * S(4), S(10) - (i == 2 ? S(4) : 0), 1 + sz / 32, 0xB0B4C2); break;
    case APP_CALC:
        rrect(x + S(7), y + S(6), S(18), S(7), S(2), 0xA8F5B4, 255);
        for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++)
            rrect(x + S(7) + c * S(7), y + S(15) + r * S(5), S(4), S(3), 1, c == 2 ? 0xFF9F0A : 0xE6E6EC, 255);
        break;
    case APP_PAINT:
        disc(x + sz / 2, y + sz / 2, S(11), 0xFFFFFF, 235);
        disc(x + S(12), y + S(12), S(3), 0xFF5A5A, 255); disc(x + S(20), y + S(12), S(3), 0xFFD84A, 255);
        disc(x + S(11), y + S(20), S(3), 0x4AD0FF, 255); disc(x + S(21), y + S(21), S(3), 0x7CE04A, 255); break;
    case APP_CLOCK:
        disc(x + sz / 2, y + sz / 2, S(12), 0xF4F4FA, 255);
        for (int i = 0; i < 12; i++) { int sn = sin60[i * 5], cs = sin60[(i * 5 + 15) % 60]; disc(x + sz / 2 + sn * S(10) / 1000, y + sz / 2 - cs * S(10) / 1000, 1, 0x30303A, 255); }
        line(x + sz / 2, y + sz / 2, x + sz / 2, y + S(9), 0x20202A); line(x + sz / 2, y + sz / 2, x + S(22), y + S(19), 0x20202A);
        line(x + sz / 2, y + sz / 2, x + S(11), y + S(21), 0xFF9F0A); break;
    case APP_MINES:
        for (int i = 0; i < 4; i++) { int sn = sin60[i * 15 % 60], cs = sin60[(i * 15 + 15) % 60]; tline(x + sz / 2 - sn * S(10) / 1000, y + sz / 2 + cs * S(10) / 1000, x + sz / 2 + sn * S(10) / 1000, y + sz / 2 - cs * S(10) / 1000, 2, 0x1A1A20); }
        disc(x + sz / 2, y + sz / 2, S(7), 0x1A1A20, 255); disc(x + S(13), y + S(13), S(2), 0xFFFFFF, 220); break;
    case APP_SNAKE:
        tline(x + S(8), y + S(23), x + S(14), y + S(23), 3, 0xFFFFFF); tline(x + S(14), y + S(23), x + S(14), y + S(12), 3, 0xFFFFFF);
        tline(x + S(14), y + S(12), x + S(22), y + S(12), 3, 0xFFFFFF); disc(x + S(23), y + S(12), S(3), 0xFFFFFF, 255); disc(x + S(24), y + S(11), 1, 0x14A046, 255); rect(x + S(25), y + S(13), S(3), 1, 0xFF3B30); break;
    case APP_TTT:
        rect(x + S(13), y + S(6), 2, S(20), 0xFFFFFF); rect(x + S(19), y + S(6), 2, S(20), 0xFFFFFF);
        rect(x + S(6), y + S(13), S(20), 2, 0xFFFFFF); rect(x + S(6), y + S(19), S(20), 2, 0xFFFFFF);
        tline(x + S(7), y + S(7), x + S(12), y + S(12), 2, 0xFFE04A); tline(x + S(12), y + S(7), x + S(7), y + S(12), 2, 0xFFE04A);
        disc(x + S(23), y + S(23), S(3), 0xFFFFFF, 255); disc(x + S(23), y + S(23), S(1), 0xEE3F66, 255); break;
    case APP_CAL:
        rrect_g(x, y, sz, S(11), R, 0xFF5A50, 0xE5342B, 255); rect(x, y + S(7), sz, S(4), 0xE5342B);
        rect(x + S(9), y + S(2), 2, S(4), 0xFFFFFF); rect(x + S(21), y + S(2), 2, S(4), 0xFFFFFF);
        for (int i = 0; i < 6; i++) rect(x + S(6) + (i % 3) * S(8), y + S(15) + (i / 3) * S(6), S(5), S(3), i == 4 ? 0xE5342B : 0x50505A);
        break;
    case APP_WEB:
        disc(x + sz / 2, y + sz / 2, S(12), 0xFFFFFF, 255); disc(x + sz / 2, y + sz / 2, S(10), 0x3C86FF, 255);
        tline(x + S(11), y + S(21), x + S(21), y + S(11), 3, 0xFFFFFF); tline(x + S(16), y + S(16), x + S(21), y + S(11), 3, 0xFF3B30);
        disc(x + sz / 2, y + sz / 2, 1, 0x20202A, 255); break;
    case APP_PIANO:
        for (int i = 0; i < 4; i++) rrect(x + S(5) + i * S(6), y + S(7), S(5), S(19), 1, 0xF2F2FA, 255);
        for (int i = 0; i < 3; i++) if (i != 1) rrect(x + S(9) + i * S(6), y + S(7), S(4), S(11), 1, 0x14151F, 255);
        break;
    case APP_2048:
        for (int i = 0; i < 4; i++) rrect(x + S(6) + (i % 2) * S(11), y + S(6) + (i / 2) * S(11), S(9), S(9), S(2), i == 0 ? 0xFFFFFF : i == 3 ? 0xFFF1C8 : 0xFFE0A0, 255);
        break;
    case APP_CRAFT: {
        int cx = x + sz / 2, hw = S(11), hh = S(6), H = S(12), ty = y + S(4);
        for (int r = 0; r < 2 * hh; r++) { int half = r < hh ? r * hw / hh : (2 * hh - r) * hw / hh; spanfill(cx - half, cx + half, ty + r, 0x6BD84A, 255); }
        for (int i = 0; i < hw; i++) { int yy = ty + hh + i * hh / hw; recta(cx - 1 - i, yy, 1, H, 0x9A6836, 255); recta(cx + i, yy, 1, H, 0x6E4A26, 255); }
        for (int i = 0; i < hw; i++) { int yy = ty + hh + i * hh / hw; recta(cx - 1 - i, yy, 1, S(3), 0x4FB03A, 255); recta(cx + i, yy, 1, S(3), 0x3C8C2C, 255); }
        break; }
    case APP_AI: avatar(x + S(2), y + S(2), sz - S(4), S(7)); break;
    case APP_MAZE:
        rect(x + S(5), y + S(5), S(22), S(22), 0x2A2E58); rect(x + S(5), y + S(5), S(6), S(22), 0xC4604A); rect(x + S(21), y + S(5), S(6), S(22), 0x5A88D2);
        rect(x + S(11), y + S(10), S(10), S(12), 0x14172E); rect(x + S(14), y + S(14), S(4), S(8), 0xFFC15A); break;
    case APP_MEM:
        rrect(x + S(5), y + S(8), S(11), S(15), S(2), 0xFFFFFF, 255); rrect(x + S(16), y + S(10), S(11), S(15), S(2), 0xFFE0F4, 255);
        disc(x + S(10), y + S(15), S(3), 0x8F32E6, 255); disc(x + S(21), y + S(17), S(3), 0xE8453C, 255); break;
    case APP_TETRIS:
        rrect(x + S(7), y + S(8), S(8), S(8), S(2), 0xF0D030, 255); rrect(x + S(15), y + S(8), S(8), S(8), S(2), 0x4CD964, 255); rrect(x + S(15), y + S(16), S(8), S(8), S(2), 0xF04C4C, 255); rrect(x + S(7), y + S(16), S(8), S(8), S(2), 0x3EE0F0, 255); break;
    case APP_BREAK:
        for (int i = 0; i < 3; i++) rrect(x + S(5) + i * S(8), y + S(7), S(7), S(5), S(1), i == 1 ? 0xFFE066 : 0xFFFFFF, 255);
        for (int i = 0; i < 3; i++) rrect(x + S(5) + i * S(8), y + S(13), S(7), S(5), S(1), 0x7CFFB0, 255);
        disc(x + S(16), y + S(21), S(2), 0xFFFFFF, 255); rrect(x + S(10), y + S(25), S(12), S(3), S(1), 0xFFFFFF, 255); break;
    case APP_FLAP:
        rect(x + S(21), y + S(4), S(6), S(10), 0x3FAE5A); rect(x + S(21), y + S(20), S(6), S(9), 0x3FAE5A); logo(x + S(4), y + S(9), S(16)); break;
    case APP_TIMER:
        disc(x + sz / 2, y + S(18), S(10), 0xFFFFFF, 255); rect(x + S(14), y + S(4), S(4), S(3), 0xFFFFFF); line(x + sz / 2, y + S(18), x + sz / 2, y + S(11), 0xE03A3A); line(x + sz / 2, y + S(18), x + S(21), y + S(18), 0xE03A3A); break;
    case APP_MON:
        for (int i = 0; i < 5; i++) { int h = S(5 + (i * 7) % 11 + 4); rrect(x + S(5) + i * S(5), y + S(26) - h, S(4), h, S(1), i % 2 ? 0x7CFFB0 : 0x62D0FF, 255); } break;
    case APP_PONG:
        rrect(x + S(5), y + S(9), S(3), S(14), 1, 0xFFFFFF, 255); rrect(x + S(24), y + S(12), S(3), S(14), 1, 0xFFFFFF, 255);
        for (int i = 0; i < 4; i++) rect(x + S(15), y + S(6) + i * S(6), 2, S(3), 0xFFFFFF40 & 0xFFFFFF); disc(x + S(12), y + S(16), S(3), 0x7CFFB0, 255); break;
    case APP_SET:
        disc(x + sz / 2, y + sz / 2, S(9), 0xFFFFFF, 255);
        for (int i = 0; i < 8; i++) { int sn = sin60[i * 60 / 8 % 60], cs = sin60[(i * 60 / 8 + 15) % 60]; disc(x + sz / 2 + sn * S(11) / 1000, y + sz / 2 - cs * S(11) / 1000, S(2), 0xFFFFFF, 255); }
        disc(x + sz / 2, y + sz / 2, S(4), 0x666C80, 255); break;
    case APP_TASKS:
        rrect(x + S(7), y + S(18), S(5), S(8), 2, 0xFFFFFF, 255); rrect(x + S(14), y + S(12), S(5), S(14), 2, 0xFFFFFF, 255); rrect(x + S(21), y + S(7), S(5), S(19), 2, 0xFFFFFF, 255); break;
    default:
        disc(x + sz / 2, y + S(9), S(2), 0xFFFFFF, 255); rect(x + sz / 2 - 1, y + S(14), S(3), S(10), 0xFFFFFF); break;
    }
    /* liquid glass: блик сверху, свет снизу, двойная кромка */
    for (int j = 0; j < sz / 2; j++) spanfill(x + S(5), x + sz - S(5), y + 1 + j, 0xFFFFFF, 52 - j * 52 / (sz / 2));
    for (int j = 0; j < S(5); j++) spanfill(x + S(7), x + sz - S(7), y + sz - 2 - j, 0xFFFFFF, 30 - j * 30 / S(5));
    rring(x, y, sz, sz, R, 0xFFFFFF, 90); rring(x + 1, y + 1, sz - 2, sz - 2, R - 1, 0xFFFFFF, 26);
    #undef S
}

static void draw_win_logo(int x, int y, int s, u32 c) {      /* четыре квадрата «Пуск» */
    rrect(x, y, s, s, 2, c, 255); rrect(x + s + 2, y, s, s, 2, c, 255);
    rrect(x, y + s + 2, s, s, 2, c, 255); rrect(x + s + 2, y + s + 2, s, s, 2, c, 255);
}

static const char *const CUR[17] = {
    "X           ", "XX          ", "XWX         ", "XWWX        ", "XWWWX       ", "XWWWWX      ", "XWWWWWX     ",
    "XWWWWWWX    ", "XWWWWWWWX   ", "XWWWWWWWWX  ", "XWWWWWXXXXX ", "XWWXWWX     ", "XWX XWWX    ",
    "XX  XWWX    ", "X    XWWX   ", "     XWWX   ", "      XX    " };
static void draw_cursor(void) {
    reset_clip();
    for (int j = 0; j < 17; j++) for (int i = 0; i < 12; i++) {
        char c = CUR[j][i];
        if (c == 'X') px(mx + i, my + j, 0x000000); else if (c == 'W') px(mx + i, my + j, 0xFFFFFF);
    }
}

/* ================= виджеты ================= */
/* ---- футуристичный стиль: скошенные углы, неоновые кромки, HUD-уголки ---- */
static void cutbox(int x, int y, int w, int h, int k, u32 fill, int fa, u32 edge, int ea) {
    for (int r = 0; r < h; r++) { int il = r < k ? k - r : 0, ir = r >= h - k ? r - (h - k) + 1 : 0; spanfill(x + il, x + w - ir, y + r, fill, fa); }
    recta(x + k, y, w - k, 1, edge, ea); recta(x, y + h - 1, w - k, 1, edge, ea); recta(x, y + k, 1, h - k, edge, ea); recta(x + w - 1, y, 1, h - k, edge, ea);
    for (int i = 0; i < k; i++) { recta(x + k - i, y + i, 1, 1, edge, ea); recta(x + w - 1 - k + i, y + h - 1 - i, 1, 1, edge, ea); }
}
static void hud_corners(int x, int y, int w, int h, int n, u32 col, int a) {
    recta(x, y, n, 2, col, a); recta(x, y, 2, n, col, a); recta(x + w - n, y, n, 2, col, a); recta(x + w - 2, y, 2, n, col, a);
    recta(x, y + h - 2, n, 2, col, a); recta(x, y + h - n, 2, n, col, a); recta(x + w - n, y + h - 2, n, 2, col, a); recta(x + w - 2, y + h - n, 2, n, col, a);
}
/* ---- Frutiger Aero: глянцевая «стеклянная» кнопка с бликом ---- */
static void gloss(int x, int y, int w, int h, u32 top, u32 bot, int k, int ea, u32 edge) {
    for (int r = 0; r < h; r++) { int il = r < k ? k - r : 0, ir = r >= h - k ? r - (h - k) + 1 : 0; spanfill(x + il, x + w - ir, y + r, lerp(top, bot, r, h), 255); }
    for (int r = 2; r < h / 2; r++) { int a = 120 - r * 120 / (h / 2) + 20; recta(x + k, y + r, w - 2 * k, 1, 0xFFFFFF, a > 0 ? a : 0); }
    for (int r = h * 2 / 3; r < h - 2; r++) recta(x + k, y + r, w - 2 * k, 1, 0xFFFFFF, (r - h * 2 / 3) * 40 / (h / 3 + 1));
    cutbox(x, y, w, h, k, 0, 0, edge, ea);
}
static void button(int x, int y, int w, int h, const char *l, int on, int primary) {
    if (primary) { cutbox(x - 4, y - 4, w + 8, h + 8, 11, C_ACC, 28, C_ACC, 0); cutbox(x - 2, y - 2, w + 4, h + 4, 9, C_ACC, 70, C_ACC, 120); gloss(x, y, w, h, mix(C_ACC, 0xFFFFFF, 90), mix(C_ACC, 0x000000, 40), 7, 255, mix(C_ACC, 0x000000, 60)); textb_c(x, y + (h - 16) / 2 + 1, w, l, 0x00203A); textb_c(x, y + (h - 16) / 2, w, l, 0xFFFFFF); return; }
    if (on) { cutbox(x - 3, y - 3, w + 6, h + 6, 10, C_ACC, 30, C_ACC, 0); cutbox(x - 1, y - 1, w + 2, h + 2, 8, C_ACC, 70, C_ACC, 110); gloss(x, y, w, h, mix(C_ACC, 0xFFFFFF, 130), mix(C_ACC, 0x000000, 15), 7, 255, C_ACC); text_c(x, y + (h - 16) / 2, w, l, ui_light ? 0x062038 : 0xFFFFFF); return; }
    gloss(x, y, w, h, mix(C_BTN, 0xFFFFFF, ui_light ? 150 : 40), mix(C_BTN, C_BTN_D, 200), 7, 230, mix(C_BORDER, C_ACC, 90));
    text_c(x, y + (h - 16) / 2, w, l, C_TEXT);
}
static void panel(int x, int y, int w, int h, u32 c) { cutbox(x, y, w, h, 9, c, 255, mix(C_BORDER, C_ACC, 70), 230); for (int r = 1; r < h / 3; r++) recta(x + 10, y + r, w - 12, 1, 0xFFFFFF, ui_light ? 70 - r * 70 / (h / 3) : 22 - r * 22 / (h / 3)); recta(x + w - 14, y, 14, 2, C_ACC, 220); recta(x, y + h - 2, 14, 2, C_ACC, 220); }

/* ================= строка меню ================= */
static const char *const WD[7] = { "Вс", "Пн", "Вт", "Ср", "Чт", "Пт", "Сб" };
static const char *const MON[12] = { "янв", "фев", "мар", "апр", "мая", "июн", "июл", "авг", "сен", "окт", "ноя", "дек" };
static int weekday(int d, int m, int y) {
    static const int t[12] = { 0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4 };
    if (m < 3) y--;
    return (y + y / 4 - y / 100 + y / 400 + t[(m - 1) % 12] + d) % 7;
}
static void clock_str(char *o) {
    int k = 0;
    const char *a = tr(WD[weekday(clk_d, clk_mo, clk_y)]);
    while (*a) o[k++] = *a++;
    o[k++] = ' '; k += itoa_(clk_d, o + k); o[k++] = ' ';
    a = tr(MON[(clk_mo - 1 + 12) % 12]); while (*a) o[k++] = *a++;
    o[k++] = ' '; o[k++] = (char)('0' + clk_h / 10); o[k++] = (char)('0' + clk_h % 10); o[k++] = ':';
    o[k++] = (char)('0' + clk_m / 10); o[k++] = (char)('0' + clk_m % 10); o[k] = 0;
}
static const char *app_name_now(void) {
    int a = top_active();
    return a >= 0 ? app_label[wins[a].type] : "LastepOS";
}
static int mb_win_x(void) { return 44 + twb(app_name_now()) + 18; }   /* пункт «Окно» */
static const char *const DD1[8] = { "О системе LastepOS", "Диспетчер задач", "Настройки", "Терминал", "Файлы", "Выйти", "Перезагрузка", "Завершение работы" };
static const char *const DD2[6] = { "Свернуть", "Развернуть", "Закрыть окно", "Свернуть все", "Следующее окно", "Закрыть все окна" };
static const char *ddlabel(int k) {
    static char b[32];
    if (dd == 1 && k == 5) { int n = 0; const char *p = "Выйти: "; while (*p) b[n++] = *p++; p = cur_name(); while (*p && n < 30) b[n++] = *p++; b[n] = 0; return b; }
    return dd == 1 ? DD1[k] : DD2[k];
}
#define DD_W 210
#define DD_IH 28
static int dd_x(void) { return dd == 1 ? 6 : mb_win_x() - 10; }
static int dd_n(void) { return dd == 1 ? 8 : 6; }
static int dd_at(int px_, int py_) {
    if (!dd) return -1;
    int x = dd_x(), y = MBAR_H + 2;
    if (!in(px_, py_, x, y, DD_W, dd_n() * DD_IH + 12)) return -1;
    int k = (py_ - y - 6) / DD_IH;
    return k >= 0 && k < dd_n() ? k : -1;
}
static void mb_geo(int *clk, int *cc, int *sp) {
    char cs[32]; clock_str(cs); int cw = tw(cs);
    *clk = SW - 12 - cw - 4; int lx = SW - 12 - cw - 40; *cc = lx - 28 - 30 - 30 - 6; *sp = *cc - 30;
}
static int cc_open, nc_open, sp_open; static u32 pn_t0;
static void draw_menubar(void) {
    reset_clip();
    { int ck, cc, sp; mb_geo(&ck, &cc, &sp); int lw = mb_win_x() + tw("Окно") + 14 - 6; shadow(6, 2, lw, MBAR_H - 4, 11, 0); glass(6, 2, lw, MBAR_H - 4, 11, gt_bar, ui_light ? 215 : 190, 5); rring(6, 2, lw, MBAR_H - 4, 11, C_BORDER, 140);
      int rx = sp - 8; shadow(rx, 2, SW - 6 - rx, MBAR_H - 4, 11, 0); glass(rx, 2, SW - 6 - rx, MBAR_H - 4, 11, gt_bar, ui_light ? 215 : 190, 5); rring(rx, 2, SW - 6 - rx, MBAR_H - 4, 11, C_BORDER, 140); }
    if (dd == 1) rrect(4, 2, 28, MBAR_H - 5, 5, C_ACC, 90);
    logo(8, 3, 21);
    textb(44, 4, app_name_now(), C_TEXT);
    if (dd == 2) rrect(mb_win_x() - 8, 2, tw("Окно") + 16, MBAR_H - 5, 5, C_ACC, 90);
    text(mb_win_x(), 4, "Окно", C_DIM);
    char cs[32]; clock_str(cs);
    int cw = tw(cs);
    text(SW - 12 - cw, 4, cs, C_TEXT);
    int lx = SW - 12 - cw - 40;
    rrect(lx, 4, 30, MBAR_H - 8, 5, C_ACC, 140);
    text_c(lx, 4, 30, lang ? "RU" : "EN", 0xFFFFFF);
    { int ix = lx - 28;                                         /* батарея */
      rring(ix, 8, 20, 10, 3, C_TEXT, 230); rrect(ix + 2, 10, 14, 6, 1, 0x32D74B, 255); rrect(ix + 21, 11, 2, 4, 1, C_TEXT, 230);
      ix -= 30; for (int k = 0; k < 4; k++) rrect(ix + k * 4, 19 - (k + 1) * 3, 3, (k + 1) * 3, 1, C_TEXT, 230);   /* сеть */
      ix -= 30; rrect(ix, 8, 12, 4, 2, C_TEXT, 230); rrect(ix + 6, 14, 12, 4, 2, C_TEXT, 230); disc(ix + 4, 10, 3, C_ACC, 255); disc(ix + 13, 16, 3, C_ACC, 255);   /* пункт управления */
      if (cc_open) rrect(ix - 6, 3, 30, MBAR_H - 6, 6, C_ACC, 90);
      ix -= 30; disc(ix + 8, 11, 5, C_TEXT, 0); rring(ix + 3, 6, 10, 10, 5, C_TEXT, 230); rect(ix + 12, 15, 2, 2, C_TEXT); line(ix + 12, 15, ix + 17, 20, C_TEXT);   /* поиск */
      if (sp_open) rrect(ix - 4, 3, 28, MBAR_H - 6, 6, C_ACC, 90); }
}
static void draw_dropdown(void) {
    if (!dd) return;
    int x = dd_x(), y = MBAR_H + 2, h = dd_n() * DD_IH + 12;
    shadow(x, y, DD_W, h, 10, 0);
    glass(x, y, DD_W, h, 10, gt_dd, 225, 6);
    rring(x, y, DD_W, h, 10, C_ACC, 140);
    for (int k = 0; k < dd_n(); k++) {
        int iy = y + 6 + k * DD_IH;
        if (k == dd_hover) { rrect(x + 5, iy, DD_W - 10, DD_IH - 2, 6, C_ACC, 255); text(x + 16, iy + 5, ddlabel(k), 0xFFFFFF); }
        else text(x + 16, iy + 5, ddlabel(k), C_TEXT);
    }
}

/* ================= док (внизу по центру, как в macOS) ================= */
#define RL_X 8
#define RL_W 58
#define RL_P 37
#define RL_Y (MBAR_H + 6)
#define RL_H (14 * RL_P + 34)
static int dock_cy(int sl) { return RL_Y + 14 + sl * RL_P + RL_P / 2 + (sl > 0 ? 8 : 0); }
static int dock_at(int px_, int py_) {                          /* -1 нет, 100 - Пуск, 0.. - приложение */
    if (!in(px_, py_, RL_X, RL_Y, RL_W, RL_H)) return -1;
    for (int sl = 0; sl <= NDOCK; sl++) if (py_ >= dock_cy(sl) - RL_P / 2 && py_ < dock_cy(sl) + RL_P / 2) return sl == 0 ? 100 : sl - 1;
    return -1;
}
static int app_running(int type, int *anyvis) {
    int n = 0; *anyvis = 0;
    for (int i = 0; i < MAXW; i++) if (wins[i].used && wins[i].type == type) { n++; if (!wins[i].min) *anyvis = 1; }
    return n;
}
static void draw_dock(void) {
    reset_clip();
    shadow(RL_X, RL_Y, RL_W, RL_H, 20, 1); glass(RL_X, RL_Y, RL_W, RL_H, 20, gt_dock, ui_light ? 200 : 185, 6); rring(RL_X, RL_Y, RL_W, RL_H, 20, C_BORDER, 170);
    int hs = dock_hover == 100 ? 0 : dock_hover >= 0 ? dock_hover + 1 : -1, act = top_active();
    for (int sl = 0; sl <= NDOCK; sl++) {
        int cy = dock_cy(sl), d = hs < 0 ? 9 : (hs > sl ? hs - sl : sl - hs);
        int sz = d == 0 ? 36 : d == 1 ? 32 : 28, x = RL_X + RL_W / 2 - sz / 2 + (d == 0 ? 3 : 0), y = cy - sz / 2;
        if (sl == 0) {
            rrect_g(x, y, sz, sz, sz / 3, mix(C_ACC, 0xFFFFFF, 60), C_ACC_D, 255);
            int q = sz / 5; for (int a_ = 0; a_ < 4; a_++) disc(x + sz / 2 + (a_ % 2 ? q : -q), cy + (a_ / 2 ? q : -q), q * 2 / 3 + 1, 0xFFFFFF, 235);
            if (menu_open) rring(x - 2, y - 2, sz + 4, sz + 4, sz / 3 + 2, C_ACC, 255);
            continue;
        }
        int t = PIN[sl - 1], vis, n = app_running(t, &vis);
        { int bo = 0, el = (int)(now_ms - bounce_t0); if (t == bounce_type && el >= 0 && el < 720) { bo = sin_d(el * 360 / 720); if (bo < 0) bo = -bo; bo = bo * 12 / 256; }
          draw_icon(t, x + bo, y, sz); }
        if (n) { if (act >= 0 && wins[act].type == t) rrect(RL_X + 3, cy - 10, 3, 20, 1, C_ACC, 255); else disc(RL_X + 4, cy, 2, C_DIM, 255); }
    }
    if (dock_hover >= 0 && !menu_open) {
        const char *l = dock_hover == 100 ? "Пуск" : app_label[PIN[dock_hover]];
        int w = tw(l) + 22, cy = dock_cy(dock_hover == 100 ? 0 : dock_hover + 1), tx = RL_X + RL_W + 8, ty = cy - 13;
        shadow(tx, ty, w, 26, 13, 0); glass(tx, ty, w, 26, 13, 0x14151E, 200, 4); text_c(tx, ty + 5, w, l, 0xFFFFFF);
    }
}
/* ---- нижняя строка состояния: окна и время ---- */
#define ST_H 24
#define ST_Y (SH - ST_H)
static int st_chip_x(int k) { return RAILR + 6 + k * 118; }
static void draw_statusbar(void) {
    reset_clip(); glass(0, ST_Y, SW, ST_H, 0, gt_bar, ui_light ? 215 : 195, 4); recta(0, ST_Y, SW, 1, C_BORDER, 200);
    int k = 0;
    for (int i = 0; i < MAXW && k < 5; i++) if (wins[i].used) {
        int x = st_chip_x(k), on = i == top_active() && !wins[i].min;
        rrect(x, ST_Y + 3, 112, ST_H - 6, 8, on ? C_ACC : C_BTN, on ? 200 : 170);
        draw_icon(wins[i].type, x + 5, ST_Y + 5, 14); set_clip(x + 24, ST_Y, x + 108, SH); text(x + 24, ST_Y + 4, app_label[wins[i].type], on ? 0xFFFFFF : C_TEXT); reset_clip(); k++;
    }
    char t[8]; t[0] = (char)('0' + clk_h / 10); t[1] = (char)('0' + clk_h % 10); t[2] = ':'; t[3] = (char)('0' + clk_m / 10); t[4] = (char)('0' + clk_m % 10); t[5] = 0;
    text_r(SW - 12, ST_Y + 4, t, C_TEXT);
    if (!k) text(RAILR + 6, ST_Y + 4, "Нет открытых окон", C_DIM);
}
static void dock_pick_win(int found) { Win *w = &wins[found]; if (w->min) { w->min = 0; front(found); } else if (found == top_active()) w->min = 1; else front(found); }
static int status_click(void) {
    if (my < ST_Y) return 0;
    int k = 0;
    for (int i = 0; i < MAXW && k < 5; i++) if (wins[i].used) { if (in(mx, my, st_chip_x(k), ST_Y + 3, 112, ST_H - 6)) { dock_pick_win(i); return 1; } k++; }
    return 1;
}
/* ================= меню «Пуск» ================= */
#define SM_X (RAILR - sm_dy)
static int sm_dy;
#define SM_Y (MBAR_H + 6)
static int fold(u16 c) { if (c >= 'A' && c <= 'Z') return c + 32; if (c >= 0x410 && c <= 0x42F) return c + 32; if (c == 0x401) return 0x451; return c; }
static int sm_match(int app) {
    if (!sqlen) return 1;
    for (int pass = 0; pass < 2; pass++) {
        const char *s = pass ? app_en[app] : app_label[app];
        u16 cps[40]; int n = 0; u16 c;
        while (*s && n < 40) { s = u8next(s, &c); cps[n++] = (u16)fold(c); }
        for (int i = 0; i + sqlen <= n; i++) {
            int ok = 1;
            for (int j = 0; j < sqlen; j++) if (cps[i + j] != fold(sq[j])) { ok = 0; break; }
            if (ok) return 1;
        }
    }
    return 0;
}
static int sm_list(int *o) { int n = 0; for (int k = 0; k < APP_COUNT; k++) if (sm_match(PIN[k]) && (!sqlen || n < 6)) o[n++] = PIN[k]; return n; }
static void sm_rect(int k, int *x, int *y, int *w, int *h) {
    if (!sqlen) { *x = SM_X + 20 + (k % 7) * 80; *y = SM_Y + 90 + (k / 7) * 76; *w = 80; *h = 76; }
    else { *x = SM_X + 20; *y = SM_Y + 92 + k * 42; *w = SM_W - 40; *h = 40; }
}
static int sm_at(int px_, int py_, int *list, int n) {
    for (int k = 0; k < n; k++) { int x, y, w, h; sm_rect(k, &x, &y, &w, &h); if (in(px_, py_, x, y, w, h)) return k; }
    return -1;
}
static void sm_close(void) { menu_open = 0; sqlen = 0; sm_hover = -1; }
static void sm_open(void) { sm_t0 = now_ms; menu_open = 1; sqlen = 0; sm_hover = -1; dd = 0; }
static void draw_startmenu(void) {
    if (!menu_open) return;
    reset_clip();
    { int el = (int)(now_ms - sm_t0), e = el < 260 ? 256 - ((256 - el * 256 / 260) * (256 - el * 256 / 260) >> 8) : 256; sm_dy = (256 - e) * 30 / 256; }
    int X = SM_X, Y = SM_Y;
    shadow(X, Y, SM_W, SM_H, 28, 1);
    glass(X, Y, SM_W, SM_H, 28, gt_sm, ui_light ? 215 : 205, 7);
    rring(X, Y, SM_W, SM_H, 28, C_ACC, 150);
    rrect(X + 20, Y + 18, SM_W - 40, 36, 18, C_FIELD, 255); rring(X + 20, Y + 18, SM_W - 40, 36, 18, sqlen ? C_ACC : C_BORDER, 255);
    char q[96]; int k = 0;
    for (int i = 0; i < sqlen; i++) k += u8enc(sq[i], q + k);
    q[k] = 0;
    if (sqlen) { text(X + 38, Y + 28, q, C_TEXT); if (blink) rect(X + 38 + tw(q), Y + 27, 1, 18, C_ACC); }
    else text(X + 38, Y + 28, "Введите для поиска приложений", C_DIM);
    int list[APP_COUNT], n = sm_list(list);
    textb(X + 26, Y + 66, sqlen ? "Результаты" : "Закреплённые", C_TEXT);
    if (!n) text_c(X, Y + 130, SM_W, "Ничего не найдено", C_DIM);
    for (int i = 0; i < n; i++) {
        int x, y, w, h; sm_rect(i, &x, &y, &w, &h);
        if (i == sm_hover || (sqlen && i == 0)) { rrect(x, y, w, h, 9, C_ACC, i == sm_hover ? 80 : 45); if (i == sm_hover) rring(x, y, w, h, 9, C_ACC, 220); }
        if (!sqlen) { draw_icon(list[i], x + w / 2 - 19, y + 8, 38); text_c(x, y + 54, w, app_label[list[i]], C_TEXT); }
        else { draw_icon(list[i], x + 8, y + 4, 32); text(x + 52, y + 11, app_label[list[i]], C_TEXT); }
    }
    int by = Y + SM_H - 62;
    recta(X + 20, by - 2, SM_W - 40, 1, C_ACC, 90);
    logo(X + 24, by + 12, 32);
    textb(X + 62, by + 20, "Lastep", C_TEXT);
    rrect(X + SM_W - 244, by + 12, 114, 32, 16, C_BTN, 255); rring(X + SM_W - 244, by + 12, 114, 32, 16, C_BORDER, 255);
    text_c(X + SM_W - 244, by + 20, 114, "Перезагрузка", C_TEXT);
    rrect(X + SM_W - 124, by + 12, 104, 32, 16, 0xE8453C, 255);
    text_c(X + SM_W - 124, by + 20, 104, "Выключение", 0xFFFFFF);
}

/* ================= Lastep AI (локальный помощник) ================= */
#define AI_MAX 10
static char ai_m[AI_MAX][400]; static u8 ai_u[AI_MAX]; static int ai_n;
static u16 ai_in[72]; static int ai_il, ai_eggs, ai_joke, ai_pend; static u32 ai_due, ai_rb;
static char ai_pb[400], ai_rx[400]; static int ai_rxn, ai_ack, ai_bridge_ok, ai_hint;
static u32 pet_act, pet_happy, pet_bub, pet_fu, pa_t0, warn_t0; static int pet_fc, pa_cur = -1, pa_cat; static char warn_txt[64];
static void pet_ev(int cat, int ms) { pet_fu = now_ms + (u32)ms; pet_fc = cat; }
static char nt_txt[6][64]; static u32 nt_ts[6]; static int nt_n;
static void notify(const char *t) { for (int i = 5; i > 0; i--) { for (int j = 0; j < 64; j++) nt_txt[i][j] = nt_txt[i - 1][j]; nt_ts[i] = nt_ts[i - 1]; } str_cpy(nt_txt[0], t, 64); nt_ts[0] = now_ms; if (nt_n < 6) nt_n++; }
static void warn(const char *t) { notify(t); str_cpy(warn_txt, t, 64); warn_t0 = now_ms; snd_play(5); pet_ev(512, 2800); dirty = 1; }
static void ai_add(const char *t, int user) {
    if (!user) { pet_bub = now_ms + 12000; pet_happy = now_ms + 3200; pet_act = now_ms; }
    if (ai_n == AI_MAX) { for (int i = 1; i < AI_MAX; i++) { str_cpy(ai_m[i - 1], ai_m[i], 400); ai_u[i - 1] = ai_u[i]; } ai_n--; }
    str_cpy(ai_m[ai_n], t, 400); ai_u[ai_n++] = (u8)user;
}
static void ai_open(void) {
    ai_il = 0; ai_pend = 0;
    if (!ai_n) { ai_add("Привет! Я Lastep AI, помощник LastepOS. Спроси про приложения, игры, пользователей или терминал. Например: «как играть в Craft».", 0); }
}
static int ai_has(const u16 *q, int n, const char *kws) {       /* kws: слова через | в нижнем регистре */
    const char *p = kws;
    while (*p) {
        u16 k[24]; int kn = 0; u16 c;
        while (*p && *p != '|') { p = u8next(p, &c); if (kn < 24) k[kn++] = c; }
        if (*p == '|') p++;
        if (kn) for (int i = 0; i + kn <= n; i++) { int ok = 1; for (int j = 0; j < kn; j++) if (q[i + j] != k[j]) { ok = 0; break; } if (ok) return 1; }
    }
    return 0;
}
static const struct { const char *k, *a; } AI_KB[] = {
    { "привет|здравств|хай|hello|добрый", "Привет! Чем могу помочь? Спроси про приложения, игры, терминал или пользователей." },
    { "кто ты|как тебя зовут|твоё имя|твое имя|ты кто|как тебя", "Я Lastep AI — локальный помощник, который живёт прямо внутри LastepOS и работает без интернета." },
    { "deepseek|дипсик|нейросет|chatgpt|gpt", "Я работаю локально, по встроенной базе знаний. У системы пока нет сетевого стека, поэтому подключить большую модель вроде DeepSeek нельзя." },
    { "craft|крафт|майнкрафт|minecraft|блок", "Craft 3D: W A S D ходьба, Q/E или стрелки поворот, R/F взгляд вверх-вниз, пробел прыжок. ЛКМ ломает блок, ПКМ ставит, 1-7 выбор блока, C крафт досок, N новый мир." },
    { "лабиринт|maze", "Лабиринт 3D: ходите стрелками или WASD, поворот Q/E. Соберите все 7 кристаллов и найдите выход. N перезапускает." },
    { "змейк|snake", "Змейка: управление стрелками, пробел пауза. Ешьте красные квадраты и не врезайтесь в стены и в себя." },
    { "2048", "2048: стрелки сдвигают плитки, одинаковые числа складываются. Цель — собрать 2048." },
    { "сапёр|сапер|mines", "Сапёр: ЛКМ открывает клетку, ПКМ ставит флажок. Числа показывают, сколько мин рядом." },
    { "пианино|piano", "Пианино: клавиши клавиатуры играют ноты, есть три готовые мелодии. Звук идёт через динамик ПК." },
    { "paint|рисова", "Paint: кисть, ластик, заливка, линия, рамка, овал и пипетка. Есть 16 цветов и отмена." },
    { "игр", "Игры: Craft 3D, Лабиринт 3D, Змейка, Сапёр, 2048, Память, Пинг-понг и Крестики-нолики. Спроси про любую из них." },
    { "приложен|программ|что умеешь|что есть", "В системе 26 приложений: терминал, проводник, браузер, блокнот, калькулятор, Paint, пианино, часы, календарь, настройки, диспетчер, 8 игр и я." },
    { "админ|права|root", "Права администратора у пользователя Lastep: он создаёт и удаляет пользователей, сбрасывает пароли (passwd имя пароль) и выполняет sudo reboot / sudo poweroff." },
    { "пароль|парол", "Пароль меняется командой passwd новый в терминале. Админ может сбросить любой: passwd имя новый. Стандартный пароль я не подсказываю — смените его." },
    { "пользовател|аккаунт|учётк|учетк", "Пользователей создаёт админ Lastep в терминале: useradd имя пароль. Список — users, выход — logout. Максимум 4 пользователя." },
    { "терминал|команд|terminal", "В терминале введите help — там все команды: файлы, calc, grep, history, users, start <имя>, run программа.exe и другие." },
    { "файл|сохран|диск|exe", "Файлы сохраняются на IDE-диск и переживают перезагрузку. Программы LEXE (.exe) запускаются командой run имя.exe в терминале." },
    { "тем|светл|тёмн|темн|оформл|цвет|акцент", "Тема и акцентный цвет меняются в Настройках: Светлое/Тёмное оформление, 4 акцента, обои и раскладка." },
    { "звук|музык", "Звуки системы идут через динамик ПК. Включить или выключить их можно в Настройках." },
    { "пуск|меню|док|запуск", "Кнопка с четырьмя квадратами в доке открывает меню Пуск: поиск и все приложения. Окно можно перетащить к верхнему краю, и оно развернётся." },
    { "версия|версию|ver", "LastepOS 1.0: оболочка Liquid Glass, смесь Windows 11 и macOS, 26 приложений, Craft 3D, пользователи с админом." },
    { "спасибо|благодар", "Всегда пожалуйста! Спрашивай ещё." },
    { "пока|до свидан|bye", "До встречи! Не забудьте выйти: меню → выход." },
    { "мяу|кот|кош|meow|мур", "Мяу! =^.^= Попробуйте команду meow в терминале, а ещё нажмите на мою аватарку пять раз." },
    { "секрет|пасхал", "Секреты любят тех, кто кликает. Моя аватарка в шапке чата умеет больше, чем кажется. Ещё есть команда в терминале." },
};
static const char *const AI_JOKES[3] = {
    "Почему программисты путают Рождество и Хэллоуин? Потому что Oct 31 == Dec 25.",
    "Ядро спрашивает приложение: ты зависло? Приложение молчит. Ядро понимает всё без слов.",
    "У оптимиста стакан наполовину полон, у программиста он в два раза больше, чем нужно." };
static void ai_reply(const u16 *q, int n, char *out) {
    char d[40];
    if (ai_has(q, n, "врем|час|сколько времени")) { out[0] = 0; const char *p = "Сейчас "; int k = 0; while (*p) out[k++] = *p++; out[k++] = (char)('0' + clk_h / 10); out[k++] = (char)('0' + clk_h % 10); out[k++] = ':'; out[k++] = (char)('0' + clk_m / 10); out[k++] = (char)('0' + clk_m % 10); out[k] = 0; return; }
    if (ai_has(q, n, "дата|число|какой день|сегодня")) { clock_str(d); str_cpy(out, "Сегодня ", 400); int k = 0; while (out[k]) k++; str_cpy(out + k, d, 400 - k); return; }
    if (ai_has(q, n, "анекдот|шутк|пошути|смешн")) { str_cpy(out, AI_JOKES[ai_joke++ % 3], 400); return; }
    if (ai_has(q, n, "как дела|как ты|самочувств")) { str_cpy(out, "Отлично, ядро не паникует, память свободна. А у вас как?", 400); return; }
    if (ai_has(q, n, "помощь|помоги|help|что спросить")) { str_cpy(out, "Спроси про: игры, Craft, терминал, пользователей, админа, пароль, файлы, тему, звук, меню Пуск, время, дату или анекдот.", 400); return; }
    for (unsigned i = 0; i < sizeof AI_KB / sizeof AI_KB[0]; i++) if (ai_has(q, n, AI_KB[i].k)) { str_cpy(out, AI_KB[i].a, 400); return; }
    str_cpy(out, "Пока не знаю, что ответить. Напиши «помощь» — расскажу, о чём я умею говорить.", 400);
}
static void ai_send(void) {
    if (!ai_il || ai_pend) return;
    char t[400]; int k = 0; u16 q[72];
    for (int i = 0; i < ai_il; i++) { q[i] = (u16)fold(ai_in[i]); if (k < 380) k += u8enc(ai_in[i], t + k); }
    t[k] = 0; ai_add(t, 1);
    ai_reply(q, ai_il, ai_pb); ai_il = 0; ai_rxn = 0; ai_ack = 0;
    while (plat_serial_get() >= 0) {}
    plat_serial_put('Q'); plat_serial_put(':'); for (int i = 0; t[i]; i++) plat_serial_put((u8)(t[i] == '\n' ? ' ' : t[i])); plat_serial_put('\n');
    ai_pend = 2; ai_due = now_ms + (ai_bridge_ok ? 90000 : 60000); snd_play(2); dirty = 1;
}
static void ai_key(u16 c) {
    if (c == '\n') { ai_send(); return; }
    if (c == 8) { if (ai_il) ai_il--; return; }
    if (c >= 32 && c < 0xE000 && ai_il < 70) ai_in[ai_il++] = c;
}
static void ai_click(int lx, int ly) {
    if (in(lx, ly, 12, 10, 40, 40)) {
        if (++ai_eggs >= 5) { ai_eggs = 0; ai_rb = now_ms + 4000; ai_add("Секрет найден! =^.^= Вы разбудили радужного котика. В терминале есть команда meow, а админа зовут Lastep.", 0); snd_play(3); }
        else snd_play(1);
        return;
    }
    if (in(lx, ly, 380, 356, 70, 34)) ai_send();
}
static int ai_lines(const char *s, int maxw, const char **ls, int *ll, int maxl) {
    int n = 0; const char *p = s;
    while (*p && n < maxl) {
        char buf[160]; int bl = 0; const char *q = p, *lastsp = 0;
        while (*q && *q != '\n') {
            u16 c; const char *nq = u8next(q, &c); int cl = (int)(nq - q);
            if (bl + cl > 150) break;
            for (int k = 0; k < cl; k++) buf[bl + k] = q[k];
            buf[bl + cl] = 0;
            if (bl > 0 && tw(buf) > maxw) break;
            bl += cl; q = nq; if (c == ' ') lastsp = q;
        }
        if (*q && *q != '\n' && lastsp && lastsp > p) q = lastsp;
        ls[n] = p; ll[n] = (int)(q - p); n++;
        if (*q == '\n') q++;
        p = q;
    }
    return n;
}
static void ai_tick(void) {
    int c, n = 0, done = 0;
    while (n++ < 64 && (c = plat_serial_get()) >= 0) {
        if (ai_pend != 2) continue;
        if (++ai_ack == 8 || c == 4) { plat_serial_put('+'); ai_ack = 0; }
        if (c == 4) { done = 1; break; }
        if ((c >= 32 || c == '\n' || c >= 0x80) && ai_rxn < 396) ai_rx[ai_rxn++] = (char)c;
    }
    if (ai_pend == 2) {
        dirty = 1;
        if (done && ai_rxn > 0) { ai_rx[ai_rxn] = 0; ai_bridge_ok = 1; ai_pend = 0; ai_add(ai_rx, 0); snd_play(1); }
        else if (now_ms >= ai_due) {
            ai_pend = 0; ai_add(ai_pb, 0);
            if (!ai_hint) { ai_hint = 1; ai_add("Мост к настоящему ИИ не найден, поэтому ответил из локальной базы. Подключение: COM1 -> TCP 127.0.0.1:4555 в VirtualBox и запуск bridge.py на компьютере (см. README_AI.txt).", 0); }
            snd_play(1);
        }
    } else if (ai_pend == 1) { dirty = 1; if (now_ms >= ai_due) { ai_pend = 0; ai_add(ai_pb, 0); snd_play(1); } }
    if (now_ms < ai_rb) dirty = 1;
}
static void ai_draw(int cx, int cy, int cw, int ch) {
    (void)ch;
    int rb = now_ms < ai_rb;
    u32 ring = rb ? mix(mix(0xFF4A4A, 0xFFD84A, (now_ms / 4) % 256), mix(0x4AD0FF, 0xB04AFF, (now_ms / 3) % 256), (now_ms / 2) % 256) : 0xFFC83A;
    rrect(cx + 10, cy + 8, 44, 44, 12, ring, 255); avatar(cx + 12, cy + 10, 40, 10);
    textb(cx + 62, cy + 12, "Lastep AI", C_TEXT);
    text(cx + 62, cy + 31, ai_bridge_ok ? "настоящий ИИ · через мост" : is_admin(cur_user) ? "локальный помощник · режим админа" : "локальный помощник · мост не найден", C_DIM);
    disc(cx + cw - 22, cy + 30, 4, 0x2FD070, 255);
    recta(cx + 10, cy + 56, cw - 20, 1, C_BORDER, 255);
    /* сообщения: снизу вверх */
    const char *ls[10]; int ll[10], hh[AI_MAX], nl[AI_MAX], maxw = 300;
    int top = cy + 62, bot = cy + 348, total = 0;
    for (int i = 0; i < ai_n; i++) { nl[i] = ai_lines(ai_m[i], maxw, ls, ll, 10); hh[i] = nl[i] * 18 + 14 + 8; }
    int first = ai_n; int acc = ai_pend ? 36 : 0;
    while (first > 0 && acc + hh[first - 1] <= bot - top) { first--; acc += hh[first]; }
    total = acc; (void)total;
    int y = top;
    set_clip(cx, top, cx + cw, bot);
    for (int i = first; i < ai_n; i++) {
        int nlines = ai_lines(ai_m[i], maxw, ls, ll, 10), bw = 0;
        for (int k = 0; k < nlines; k++) { char b[160]; int l = ll[k] > 159 ? 159 : ll[k]; for (int z = 0; z < l; z++) b[z] = ls[k][z]; b[l] = 0; int w = tw(b); if (w > bw) bw = w; }
        bw += 20; int bh = nlines * 18 + 14, bx = ai_u[i] ? cx + cw - 10 - bw : cx + 50;
        if (ai_u[i]) { rrect(bx, y, bw, bh, 12, C_ACC, 255); }
        else { avatar(cx + 12, y + bh - 28, 28, 7); rrect(bx, y, bw, bh, 12, C_BTN, 255); rring(bx, y, bw, bh, 12, C_BORDER, 255); }
        for (int k = 0; k < nlines; k++) { char b[160]; int l = ll[k] > 159 ? 159 : ll[k]; for (int z = 0; z < l; z++) b[z] = ls[k][z]; b[l] = 0; text(bx + 10, y + 7 + k * 18, b, ai_u[i] ? 0xFFFFFF : C_TEXT); }
        y += bh + 8;
    }
    if (ai_pend) { avatar(cx + 12, y + 2, 28, 7); rrect(cx + 50, y, 60, 30, 12, C_BTN, 255); int ph = (int)(now_ms / 250) % 3; for (int k = 0; k < 3; k++) disc(cx + 68 + k * 14, y + 15 - (k == ph ? 3 : 0), 3, C_DIM, 255); }
    set_clip(cx, cy, cx + cw, cy + 400);
    /* ввод */
    rrect(cx + 10, cy + 356, 360, 34, 17, C_FIELD, 255); rring(cx + 10, cy + 356, 360, 34, 17, C_ACC, 255);
    char t[200]; int k = 0; for (int i = 0; i < ai_il; i++) k += u8enc(ai_in[i], t + k); t[k] = 0;
    int tx = cx + 26; const char *shown = t; while (tw(shown) > 326 && *shown) { u16 c; shown = u8next(shown, &c); }
    if (ai_il) text(tx, cy + 365, shown, C_TEXT); else text(tx, cy + 365, "Напишите сообщение…", C_DIM);
    if (blink) rect(tx + (ai_il ? tw(shown) : 0), cy + 364, 1, 18, C_ACC);
    button(cx + 380, cy + 356, 70, 34, "Отпр.", 0, 1);
}

/* ================= окно ================= */
/* ================= Пиксельный помощник на рабочем столе ================= */
typedef struct { u16 dur; u8 e, h, p, m, r, f; u16 cats; } PetAct;
#include "pet_acts.h"
#define PS 4
#define PET_X (SW - 96)
#define PET_Y (MBAR_H + 6)
static const char *const PET_H[11] = {
    "kk..........kk", "kgk........kgk", "kggk......kggk", "kgggkkkkkkgggk", "kgggdggggdgggk", "kggggggggggggk",
    "kggggggggggggk", "kggggwwwwggggk", "kggggwwwwggggk", "kggggggggggggk", "kkkkkkkkkkkkkk" };
static u16 pet_in[72]; static int pet_il, pet_focus, pet_open; static u32 pet_hov_t, pet_frame;
static int pet_cov(int x, int y) {
    for (int k = 0; k < nz; k++) { Win *w = &wins[zo[k]]; if (!w->min && in(x, y, w->x, w->y, w->w, w->h)) return 1; }
    return 0;
}
static void pb(int gx, int gy, int w, int h, u32 c) { rect(PET_X + gx * PS, PET_Y + gy * PS, w * PS, h * PS, c); }
static void pet_heart(int x, int y, int a) {
    static const char *const H5[5] = { ".k.k.", "kkkkk", "kkkkk", ".kkk.", "..k.." };
    for (int r = 0; r < 5; r++) for (int c = 0; c < 5; c++) if (H5[r][c] == 'k') recta(x + c * 2, y + r * 2, 2, 2, 0xFF5C8A, a);
}
static u32 pet_wake; static int pet_last;
static int pet_st(void) {
    int raw;
    if (ai_pend) raw = 2;
    else if (pet_open || pet_focus) raw = 1;
    else if (now_ms < pet_happy) raw = 3;
    else if (fade_t0 && now_ms - fade_t0 < 3600) raw = 6;
    else if (now_ms - pet_act > 45000) raw = 4;
    else raw = 0;
    if (pet_last == 4 && raw != 4) pet_wake = now_ms + 1500;
    pet_last = raw;
    if (raw != 4 && raw != 2 && now_ms < pet_wake) return 5;
    return raw;
}
static void pet_update(void) {
    int hv = !login && !menu_open && !dd && in(mx, my, PET_X, PET_Y, 88, 80) && !pet_cov(mx, my);
    if (hv) { if (!pet_open) pet_hov_t = now_ms; pet_open = 1; pet_act = now_ms; }
    else if (pet_open && !pet_focus && !pet_il && !in(mx, my, PET_X - 270, PET_Y, 274, 150)) pet_open = 0;
}
static void pet_geo(int *bx, int *by, int *bw, int *bh, int *ix, int *iy) {
    *bx = PET_X - 266; *bw = 256; *by = PET_Y + 2; *bh = 0;
    if (now_ms < pet_bub && ai_n > 0 && !ai_u[ai_n - 1]) { const char *ls[10]; int ll[10]; int n = ai_lines(ai_m[ai_n - 1], 226, ls, ll, 10); if (n > 5) n = 5; *bh = n * 18 + 16; }
    *ix = *bx; *iy = *by + (*bh ? *bh + 8 : 22);
}
static void pet_send(void) {
    if (!pet_il || ai_pend) return;
    for (int i = 0; i < pet_il; i++) ai_in[i] = pet_in[i];
    ai_il = pet_il; pet_il = 0; ai_send(); pet_act = now_ms;
}
static int pet_click(void) {
    int bx, by, bw, bh, ix, iy; pet_geo(&bx, &by, &bw, &bh, &ix, &iy); pet_act = now_ms;
    if (pet_open && in(mx, my, ix, iy, 256, 34)) { pet_focus = 1; if (in(mx, my, ix + 208, iy, 48, 34)) pet_send(); return 1; }
    if (!pet_cov(mx, my) && in(mx, my, PET_X, PET_Y, 88, 80)) { pet_focus = 1; pet_open = 1; pet_ev(128, 2800); snd_play(1); return 1; }
    if (bh && in(mx, my, bx, by, bw, bh)) { pet_bub = 0; return 1; }
    pet_focus = 0; return 0;
}
static void pet_key(u16 c) {
    pet_act = now_ms;
    if (c == 27) pet_focus = 0;
    else if (c == '\n') pet_send();
    else if (c == '\b') { if (pet_il) pet_il--; }
    else if (c >= 32 && c < 0xE000 && pet_il < 70) pet_in[pet_il++] = c;
}
static void pet_eye3(int side, int ty, int hx, int hy, int tt, int dx, int dy) {
    int x0 = 7 + side * 6 + hx; const u32 K = 0x1A1A1A;
    switch (ty) {
    default: pb(x0 + dx, hy + 5 + dy, 2, 2, K); break;
    case 1: pb(x0, hy + 6, 2, 1, K); break;
    case 2: pb(x0 - 1, hy + 6, 1, 1, K); pb(x0, hy + 5, 2, 1, K); pb(x0 + 2, hy + 6, 1, 1, K); break;
    case 3: pet_eye3(side, side == 0 ? 1 : 0, hx, hy, tt, dx, dy); break;
    case 4: pet_eye3(side, side == 1 ? 1 : 0, hx, hy, tt, dx, dy); break;
    case 5: pb(x0 - 1, hy + 4, 4, 4, 0xFFFFFF); pb(x0 + (dx > 0), hy + 5, 2, 2, K); break;
    case 6: pb(x0, hy + 7, 2, 1, K); pb(x0, hy + 6, 2, 1, 0x2A5A44); break;
    case 7: { int q = (tt / 450) % 4; pet_eye3(side, 0, hx, hy, tt, q == 0 ? -1 : q == 2 ? 1 : 0, 1); } break;
    case 8: { static const signed char X[4] = { 0, 1, 0, -1 }, Y[4] = { 0, 1, 2, 1 }; int q = (tt / 220) % 4; pb(x0 + X[q], hy + 4 + Y[q], 2, 2, K); } break;
    case 9: pb(x0 + (side ? -1 : 1), hy + 6, 2, 2, K); break;
    case 10: { u32 c = (tt / 150) % 2 ? 0xFFFFFF : 0xFFD84A; pb(x0 - 1, hy + 5, 3, 1, c); pb(x0, hy + 4, 1, 3, c); } break;
    case 11: pb(x0 - 1, hy + 5, 1, 1, 0xFF5C8A); pb(x0 + 1, hy + 5, 1, 1, 0xFF5C8A); pb(x0 - 1, hy + 6, 3, 1, 0xFF5C8A); pb(x0, hy + 7, 1, 1, 0xFF5C8A); break;
    case 12: pb(x0 - 1, hy + 5, 1, 1, K); pb(x0 + 1, hy + 5, 1, 1, K); pb(x0, hy + 6, 1, 1, K); pb(x0 - 1, hy + 7, 1, 1, K); pb(x0 + 1, hy + 7, 1, 1, K); break;
    case 13: pb(x0 - (side ? 0 : 1), hy + 4, 1, 1, K); pb(x0 + (side ? 1 : 0), hy + 5, 1, 1, K); pb(x0, hy + 6, 2, 2, K); break;
    case 14: pb(x0 + (side ? 1 : -1), hy + 4, 1, 1, K); pb(x0 + (side ? 0 : 0), hy + 5, 1, 1, K); pb(x0, hy + 6, 2, 2, K); break;
    case 15: pb(x0, hy + 4, 2, 2, K); break;
    case 16: pb(x0, hy + 7, 2, 2, K); break;
    case 17: pet_eye3(side, (tt / 100) % 2 ? 1 : 0, hx, hy, tt, dx, dy); break;
    }
}
static void pet_mouth(int m, int hx, int hy, int tt) {
    const u32 K = 0x1A1A1A, P = 0xFF7C9A;
    switch (m) {
    default: pb(10 + hx, hy + 8, 2, 1, K); break;
    case 1: if ((tt / 200) % 3 != 2) { pb(9 + hx, hy + 8, 4, 1, K); pb(10 + hx, hy + 9, 2, 1, P); } else pb(10 + hx, hy + 8, 2, 1, K); break;
    case 2: pb(10 + hx, hy + 8, 2, 1, K); pb(10 + hx, hy + 9, 2, 1, P); break;
    case 3: pb(10 + hx, hy + 8, 2, 2, K); break;
    case 4: pb(9 + hx, hy + 8, 1, 1, K); pb(10 + hx, hy + 9, 2, 1, K); pb(12 + hx, hy + 8, 1, 1, K); break;
    case 5: pb(9 + hx, hy + 9, 1, 1, K); pb(10 + hx, hy + 8, 2, 1, K); pb(12 + hx, hy + 9, 1, 1, K); break;
    case 6: if ((tt / 180) % 2) { pb(9 + hx, hy + 8, 4, 1, K); pb(10 + hx, hy + 9, 2, 1, P); } else pb(10 + hx, hy + 8, 2, 1, K); break;
    case 7: pb(9 + hx, hy + 8, 4, 1, K); pb(10 + hx, hy + 9, 2, 1, P); if ((tt / 250) % 2) pb(9 + hx, hy + 9, 1, 1, K); break;
    case 8: pb(9 + hx, hy + 8, 4, 1, K); break;
    }
}
static void pet_hat(int hx, int hy, u32 a, u32 b) {
    pb(4 + hx + 6, hy, 3, 1, a); pb(4 + hx + 5, hy + 1, 5, 1, a); pb(4 + hx + 4, hy + 2, 6, 1, a);
    pb(4 + hx + 4, hy + 3, 6, 1, b); pb(4 + hx + 9, hy - 1, 2, 1, b); pb(4 + hx + 9, hy, 1, 1, b);
}
static void pet_fx(int f, int tt, int t, int hx, int hy, int sx, int sy) {
    static const u32 PAL[5] = { 0xFF5C8A, 0xFFD84A, 0x4A90FF, 0x7DFFB4, 0xFF8A2A };
    switch (f) {
    case 1: for (int h = 0; h < 3; h++) { int p = (t / 18 + h * 40) % 120; pet_heart(PET_X + 6 + h * 26 + sin60[(p / 2) % 60] * 4 / 1000, PET_Y + 56 - p * 52 / 120, 255 - p * 2); } break;
    case 2: for (int i = 0; i < 3; i++) { int p = (t / 16 + i * 45) % 140, x = PET_X + (i == 1 ? 78 : i == 0 ? -12 : 84) + sin60[(p / 2) % 60] * 5 / 1000, y = PET_Y + 56 - p * 52 / 140, a = 255 - p * 255 / 160;
        recta(x, y + 8, 6, 5, PAL[i], a); recta(x + 5, y, 1, 11, PAL[i], a); recta(x + 5, y, 4, 2, PAL[i], a); } break;
    case 3: { static const signed char P[5][2] = { { -10, 6 }, { 92, 12 }, { 80, 50 }, { -6, 40 }, { 44, -2 } };
        for (int i = 0; i < 5; i++) { int ph = (t / 90 + i * 3) % 8, s = ph < 4 ? ph : 8 - ph, x = PET_X + P[i][0], y = PET_Y + P[i][1];
            recta(x - s * 2, y, s * 4 + 2, 2, 0xFFE680, 230); recta(x, y - s * 2, 2, s * 4 + 2, 0xFFE680, 230); } } break;
    case 4: for (int h = 0; h < 2; h++) { int p = (t / 20 + h * 40) % 100; textb(PET_X + 70 + p / 8, PET_Y + 34 - p / 4, h ? "Z" : "z", mix(C_DIM, C_TEXT, p)); } break;
    case 5: { int x = PET_X + (18 + hx) * PS + 1, y = PET_Y + (hy + 1) * PS + (tt / 50) % 16; recta(x + 1, y, 3, 3, 0x6EC6FF, 230); recta(x, y + 3, 5, 5, 0x6EC6FF, 230); } break;
    case 6: if ((tt / 200) % 2) { int x = PET_X + (18 + hx) * PS, y = PET_Y + hy * PS; recta(x, y + 4, 12, 3, 0xFF3B30, 255); recta(x + 4, y, 3, 12, 0xFF3B30, 255); } break;
    case 7: pb(19, 0, 2, 2, 0xFFD84A); pb(19, 2, 2, 1, 0x9AA3B5); if ((tt / 200) % 2) { pb(18, -1, 1, 1, 0xFFD84A); pb(21, -1, 1, 1, 0xFFD84A); } break;
    case 8: for (int i = 0; i < 3; i++) { int a = (t / 40 + i * 20) % 60, x = PET_X + 44 + hx * PS + 34 * sin60[(a + 15) % 60] / 1000, y = PET_Y + (hy + 1) * PS + 8 * sin60[a] / 1000; recta(x - 2, y - 2, 5, 5, 0xFFD84A, 255); } break;
    case 9: for (int i = 0; i < 16; i++) { int p = (t / 14 + i * 29) % 110, x = PET_X - 10 + (i * 37) % 110 + sin60[(p + i * 7) % 60] * 4 / 1000; recta(x, PET_Y - 4 + p, 4, 3, PAL[i % 5], p > 90 ? (110 - p) * 12 : 255); } break;
    case 10: for (int i = 0; i < 22; i++) { int p = (t / 25 + i * 31) % 150, x = PET_X - 170 + (i * 97) % 290 + sin60[(p / 2 + i * 9) % 60] * 6 / 1000; recta(x, PET_Y - 6 + p, 3, 3, 0xFFFFFF, 220); } break;
    case 11: for (int i = 0; i < 16; i++) { int x = PET_X - 60 + (i * 53) % 160, y = PET_Y - 6 + (t / 6 + i * 41) % 110; recta(x, y, 1, 7, 0x6EC6FF, 170); } break;
    case 12: for (int i = 0; i < 4; i++) { int p = (t / 20 + i * 40) % 160, x = PET_X + 74 + (i % 2) * 8 + sin60[(p / 2 + i * 9) % 60] * 5 / 1000; disc(x, PET_Y + 50 - p / 3, 3 + i % 3, 0xBFE8FF, 130); } break;
    case 13: for (int i = 0; i < 3; i++) { int p = (t / 25 + i * 30) % 90; disc(sx + sin60[(p + i * 10) % 60] * 4 / 1000, sy - p / 3, 3 + p / 30, 0xFFFFFF, 160 - p); } break;
    case 14: { int o = (tt / 40) % 24; recta(PET_X + (7 + hx) * PS, PET_Y + (hy + 7) * PS + o, 3, 6, 0x6EC6FF, 200); recta(PET_X + (13 + hx) * PS, PET_Y + (hy + 7) * PS + (o + 8) % 24, 3, 6, 0x6EC6FF, 200); } break;
    case 15: textb(PET_X + 78, PET_Y - 4 + (tt / 150) % 2 * 2, "!", 0xFF3B30); break;
    case 16: if ((t / 400) % 2) textb(PET_X + 78, PET_Y, "?", C_ACC); break;
    case 17: { int n = (tt / 350) % 4; for (int i = 0; i < n; i++) recta(PET_X + 72 + i * 7, PET_Y + 4, 4, 4, C_DIM, 255); } break;
    case 18: for (int i = 0; i < 8; i++) { int p = (t / 30 + i * 37) % 150, x = PET_X - 40 + (i * 29) % 160 + sin60[(p / 2 + i * 9) % 60] * 10 / 1000; recta(x, PET_Y - 6 + p * 7 / 10, 4, 3, 0xFFB7D0, 230); } break;
    case 19: for (int i = 0; i < 6; i++) { int h = 2 + (t / 70 + i * 3) % 4, x = PET_X + (3 + i * 3) * PS; recta(x, PET_Y + 40 - h * 3, 8, h * 3, 0xFF8A2A, 220); recta(x + 2, PET_Y + 40 - h * 2, 4, h * 2, 0xFFD84A, 230); } break;
    case 20: { int x = PET_X + 78, y = PET_Y; rect(x + 8, y, 6, 8, 0xFFF07A); rect(x + 3, y + 8, 11, 5, 0xFFF07A); rect(x + 3, y + 13, 6, 9, 0xFFF07A);
        if (tt % 900 < 120) recta(PET_X - 40, PET_Y - 4, 140, 100, 0xFFFFFF, 90); } break;
    case 21: for (int i = 0; i < 12; i++) { int a = (t / 10 + i * 21) % 100, al = a < 50 ? a * 4 : (100 - a) * 4, x = PET_X - 150 + (i * 83) % 250, y = PET_Y + (i * 47) % 100 - 4;
        recta(x, y, 2, 2, 0xFFFFFF, al); if (i % 4 == 0) { recta(x - 2, y, 6, 1, 0xFFFFFF, al); recta(x, y - 2, 1, 6, 0xFFFFFF, al); } } break;
    }
}
static void pet_pick(int cat) {
    int n = 0, c[PET_NACT];
    for (int i = 0; i < PET_NACT; i++) if ((PACTS[i].cats & cat) && i != pa_cur) c[n++] = i;
    if (!n) return;
    int k = c[rnd() % (u32)n];
    if (cat == 1 && (rnd() & 1) && pa_cur != 0) k = 0;
    pa_cur = k; pa_cat = cat; pa_t0 = now_ms;
}
static void pet_draw(void) {
    static const u16 CATM[7] = { 1, 8, 4, 2, 16, 32, 64 };
    int st = pet_st(), t = (int)now_ms, cat = now_ms < pet_fu ? pet_fc : CATM[st];
    if (pa_cur < 0 || cat != pa_cat || (int)(now_ms - pa_t0) >= PACTS[pa_cur].dur) pet_pick(cat);
    if (pa_cur < 0) return;
    const PetAct *A = &PACTS[pa_cur]; int tt = (int)(now_ms - pa_t0);
    int hx = 0, hy = 1, dx = 0, dy = 1, ey = A->e;
    switch (A->h) {
    case 1: hy = 1 + (tt / 300) % 2; break;
    case 2: hy = (tt / 260) % 3 == 0 ? 2 : 1; break;
    case 3: { int q = (tt / 110) % 4; hx = q == 1 ? 1 : q == 3 ? -1 : 0; } break;
    case 4: { int q = (tt / 450) % 4; hx = q == 1 ? 1 : q == 3 ? -1 : 0; } break;
    case 5: { int f = tt * 100 / (A->dur ? A->dur : 1); hy = 1 + (f < 50 ? f : 100 - f) * 8 / 50; } break;
    case 6: hy = 4; hx = (tt / 800) % 2 ? 1 : -1; break;
    case 7: hy = (tt / 180) % 2 ? 1 : -1; break;
    case 8: hy = 0; break;
    case 9: hy = 3; break;
    case 10: { int q = (tt / 450) % 4; hx = q == 1 ? 1 : q == 3 ? -1 : 0; hy = 1 + (tt / 450) % 2; } break;
    case 11: hx = (tt / 1600) % 2; break;
    case 12: hy = (tt / 150) % 2 ? 1 : 0; break;
    case 13: hx = -1; break;
    }
    if (cat == 8 && ey == 0) { dy = my > PET_Y + 50 ? 1 : 0; dx = mx < PET_X + 30 ? -1 : mx > PET_X + 60 ? 1 : 0; }
    if ((ey == 0 || ey == 7 || ey == 15 || ey == 16) && cat != 16 && (t % 3300) < 130) ey = 1;
    /* голова */
    for (int r = 0; r < 11; r++) for (int c = 0; c < 14; c++) {
        char ch = PET_H[r][c]; if (ch == '.') continue;
        pb(4 + hx + c, hy + r, 1, 1, ch == 'k' ? 0x1A1A1A : ch == 'g' ? 0x7DFFB4 : ch == 'd' ? 0x4FCB8E : 0xFFFFFF);
    }
    pet_eye3(0, ey, hx, hy, tt, dx, dy); pet_eye3(1, ey, hx, hy, tt, dx, dy);
    pet_mouth(A->m, hx, hy, tt);
    if (A->p == 9 || ey == 11 || (A->m == 4 && (ey == 2 || ey == 10))) { pb(5 + hx, hy + 7, 2, 1, 0xFF9DB5); pb(15 + hx, hy + 7, 2, 1, 0xFF9DB5); }
    /* реквизит на голове */
    switch (A->r) {
    case 2: pb(4 + hx + 2, hy - 1, 10, 1, 0x2A2F3F); pb(3 + hx, hy, 1, 4, 0x2A2F3F); pb(18 + hx, hy, 1, 4, 0x2A2F3F); pb(2 + hx, hy + 4, 2, 4, 0x4A90FF); pb(18 + hx, hy + 4, 2, 4, 0x4A90FF); break;
    case 3: for (int s = 0; s < 2; s++) { int x = 6 + s * 6 + hx; pb(x, hy + 4, 4, 1, 0x333A4D); pb(x, hy + 7, 4, 1, 0x333A4D); pb(x, hy + 5, 1, 2, 0x333A4D); pb(x + 3, hy + 5, 1, 2, 0x333A4D); } pb(10 + hx, hy + 5, 2, 1, 0x333A4D); break;
    case 4: pb(6 + hx, hy + 4, 4, 3, 0x111111); pb(12 + hx, hy + 4, 4, 3, 0x111111); pb(10 + hx, hy + 4, 2, 1, 0x111111); pb(7 + hx, hy + 4, 1, 1, 0x5A6A8A); pb(13 + hx, hy + 4, 1, 1, 0x5A6A8A); break;
    case 5: pb(4 + hx + 6, hy - 1, 2, 1, 0xFFD84A); pb(4 + hx + 5, hy, 4, 1, 0xFF5C8A); pb(4 + hx + 4, hy + 1, 6, 1, 0x4A90FF); pb(4 + hx + 3, hy + 2, 8, 1, 0xFF5C8A); break;
    case 6: pb(4 + hx + 3, hy - 1, 1, 1, 0xFFD84A); pb(4 + hx + 6, hy - 1, 2, 1, 0xFFD84A); pb(4 + hx + 10, hy - 1, 1, 1, 0xFFD84A); pb(4 + hx + 3, hy, 8, 1, 0xFFD84A); pb(4 + hx + 3, hy + 1, 8, 1, 0xE8A800); pb(4 + hx + 6, hy, 2, 1, 0xE5342B); break;
    case 11: pb(4 + hx, hy + 9, 14, 1, 0xE5342B); pb(4 + hx + 3, hy + 9, 2, 1, 0xFFFFFF); pb(4 + hx + 9, hy + 9, 2, 1, 0xFFFFFF); pb(4 + hx + 11, hy + 10, 2, 1, 0xE5342B); break;
    case 12: pb(4 + hx + 10, hy, 1, 1, 0xFFD84A); pb(4 + hx + 9, hy, 1, 1, 0xFF9DB5); pb(4 + hx + 11, hy, 1, 1, 0xFF9DB5); pb(4 + hx + 10, hy - 1, 1, 1, 0xFF9DB5); pb(4 + hx + 10, hy + 1, 1, 1, 0xFF9DB5); break;
    case 13: pet_hat(hx, hy, 0x4A5A9A, 0xFFFFFF); pb(4 + hx + 10, hy + 1, 2, 1, 0x4A5A9A); pb(4 + hx + 11, hy + 2, 2, 1, 0x4A5A9A); break;
    case 14: pb(8 + hx, hy + 9, 5, 1, 0x4A90FF); pb(13 + hx, hy + 8, 1, 3, 0x4A90FF); pb(8 + hx, hy + 9, 1, 1, 0xFFFFFF); break;
    case 0: { int d, mo, y; plat_date(&d, &mo, &y); if ((mo == 12 && d >= 15) || (mo == 1 && d <= 10)) pet_hat(hx, hy, 0xE5342B, 0xFFFFFF); } break;
    }
    /* ноутбук */
    pb(2, 10, 18, 1, 0xC9D1E0); pb(1, 11, 20, 5, 0x9AA3B5); pb(2, 16, 18, 1, 0x6C7488); pb(10, 11, 2, 1, 0x6C7488);
    if (cat == 4) { for (int i = 0; i < 3; i++) pb(8 + i * 2, 13, 1, 1, (t / 200) % 3 == i ? 0xFFD84A : 0x6C7488); }
    else pb(10, 13, 2, 2, (t / 700) % 2 ? 0x7DFFB4 : 0xD8FFEA);
    pb(0, 17, 22, 1, 0x4F566A); pb(2, 18, 18, 1, 0x3A4052);
    /* реквизит на ноутбуке и рядом */
    int sx = PET_X + 80, sy = PET_Y + 28;
    switch (A->r) {
    case 1: { int gy = A->p == 12 ? 5 : 7, gx = A->p == 12 ? 18 : 19; pb(gx, gy, 3, 3, 0xFFFFFF); pb(gx + 3, gy + 1, 1, 1, 0xFFFFFF); pb(gx, gy, 3, 1, 0x7A4A2A); sx = PET_X + (gx + 1) * PS + 2; sy = PET_Y + (gy - 1) * PS; } break;
    case 7: pb(4, 8, 6, 2, 0xF4F1E8); pb(10, 8, 6, 2, 0xE9E5D8); pb(9, 8, 1, 2, 0x8A5A3A); pb(5, 9, 4, 1, 0xB8B2A2); pb(11, 9, 4, 1, 0xB8B2A2); break;
    case 8: { int sw = sin60[(t / 40) % 60] * 6 / 1000, bx = PET_X - 24 + sw; disc(bx, PET_Y + 24, 14, 0xE5342B, 255); recta(bx - 8, PET_Y + 14, 5, 5, 0xFFFFFF, 120); rect(bx, PET_Y + 38, 1, 22, 0xC9D1E0); rect(bx, PET_Y + 59, PET_X + 8 - bx, 1, 0xC9D1E0); } break;
    case 9: { int g = 1 + (tt / 1200) % 3; pb(-4, 14, 4, 3, 0xC96B3B); pb(-3, 14 - g, 1, g, 0x3FAE5A); pb(-4, 13 - g, 2, 1, 0x3FAE5A); pb(-2, 12 - g, 2, 1, 0x3FAE5A); } break;
    case 10: pb(-4, 16, 3, 1, 0x4F566A); pb(-3, 12, 1, 4, 0x9AA3B5); pb(-5, 11, 4, 1, 0xFFD84A); recta(PET_X - 26, PET_Y + 48, 28, 24, 0xFFE9A0, 70 + (t / 300) % 2 * 20); break;
    case 15: pb(20, 5, 3, 2, 0xFFD84A); pb(21, 7, 1, 1, 0xE8A800); pb(20, 8, 3, 1, 0xE8A800); pb(19, 5, 1, 1, 0xFFD84A); pb(23, 5, 1, 1, 0xFFD84A); break;
    }
    /* лапы */
    int lx = 1, rx = 18, pl = 9 + (t / 130) % 2, pr = 9 + (t / 130 + 1) % 2, lw = 0, rw = 0;
    switch (A->p) {
    case 1: pl = 9 + (t / 70) % 2; pr = 9 + (t / 70 + 1) % 2; break;
    case 2: pl = 9 + (t / 380) % 2; pr = 10; break;
    case 3: pl = pr = 10; break;
    case 4: pr = 6 + (tt / 140) % 2; rw = 1; pl = 10; break;
    case 5: pl = 6 + (tt / 140) % 2; lw = 1; pr = 10; break;
    case 6: pl = 6 + (tt / 140) % 2; pr = 6 + (tt / 140 + 1) % 2; lw = rw = 1; break;
    case 7: { int q = (tt / 110) % 2; pl = pr = 6; lx = 1 + q * 3; rx = 18 - q * 3; lw = rw = 1; } break;
    case 8: pl = pr = 4 + (tt / 200) % 2; lw = rw = 1; break;
    case 9: pl = pr = 7; lx = 3; rx = 16; break;
    case 10: pl = (tt / 100) % 2 ? 8 : 10; pr = (tt / 100) % 2 ? 10 : 8; break;
    case 11: pl = pr = 3; lw = rw = 1; break;
    case 12: pr = 7; rw = 1; pl = 10; break;
    }
    if (rw) pb(rx + 1, pr + 2, 1, 10 - (pr + 2), 0x7DFFB4);
    if (lw) pb(lx + 1, pl + 2, 1, 10 - (pl + 2), 0x7DFFB4);
    pb(lx, pl, 3, 1, 0x1A1A1A); pb(lx, pl + 1, 3, 1, 0x7DFFB4); pb(rx, pr, 3, 1, 0x1A1A1A); pb(rx, pr + 1, 3, 1, 0x7DFFB4);
    pet_fx(A->f, tt, t, hx, hy, sx, sy);
}
static void draw_warn(void) {
    if (!warn_txt[0]) return;
    int el = (int)(now_ms - warn_t0); if (el > 3300) { warn_txt[0] = 0; return; }
    int off = el < 250 ? -(250 - el) * 70 / 250 : el > 3000 ? -(el - 3000) * 70 / 300 : 0;
    int W = 360, H = 56, x = SW / 2 - W / 2, y = MBAR_H + 10 + off; reset_clip();
    shadow(x, y, W, H, 20, 1); glass(x, y, W, H, 20, gt_wd, ui_light ? 215 : 150, 8); rring(x, y, W, H, 20, 0xFFB020, 230);
    logo(x + 10, y + 8, 40); textb(x + 62, y + 9, "Предупреждение", 0xFFB020); text(x + 62, y + 29, warn_txt, C_TEXT);
}
/* ================= LastepOS 1.0: Центр управления, Центр уведомлений, Spotlight ================= */
static int bright = 100, vol = 100, cc_drag, sp_sel, sp_il; static u16 sp_in[40];
#define PNW 330
static int pn_off(void) { int el = (int)(now_ms - pn_t0); return el < 220 ? -(220 - el) * 30 / 220 : 0; }
static void panels_close(void) { cc_open = nc_open = sp_open = 0; sqlen = 0; }
static void open_panel(int which) {
    int was = which == 1 ? cc_open : which == 2 ? nc_open : sp_open;
    panels_close(); sm_close(); dd = 0;
    if (!was) { if (which == 1) cc_open = 1; else if (which == 2) nc_open = 1; else { sp_open = 1; sp_il = 0; sp_sel = 0; sqlen = 0; } pn_t0 = now_ms; snd_play(7); }
    dirty = 1;
}
static void set_wall(int i) { wall_idx = i & 3; make_wall(); dirty = 1; }
/* калькулятор для Spotlight: целые числа, + - * / и скобки */
static const char *ev_p; static int ev_err;
static long ev_expr(void);
static long ev_atom(void) {
    while (*ev_p == ' ') ev_p++;
    if (*ev_p == '(') { ev_p++; long v = ev_expr(); while (*ev_p == ' ') ev_p++; if (*ev_p == ')') ev_p++; else ev_err = 1; return v; }
    if (*ev_p == '-') { ev_p++; return -ev_atom(); }
    if (*ev_p < '0' || *ev_p > '9') { ev_err = 1; return 0; }
    long v = 0; while (*ev_p >= '0' && *ev_p <= '9') { v = v * 10 + (*ev_p - '0'); if (v > 1000000000L) v = 1000000000L; ev_p++; }
    return v;
}
static long ev_term(void) {
    long v = ev_atom();
    for (;;) { while (*ev_p == ' ') ev_p++;
        if (*ev_p == '*') { ev_p++; v *= ev_atom(); } else if (*ev_p == '/') { ev_p++; long d = ev_atom(); if (!d) { ev_err = 1; return 0; } v /= d; } else return v;
        if (v > 2000000000L) v = 2000000000L; if (v < -2000000000L) v = -2000000000L; }
}
static long ev_expr(void) {
    long v = ev_term();
    for (;;) { while (*ev_p == ' ') ev_p++;
        if (*ev_p == '+') { ev_p++; v += ev_term(); } else if (*ev_p == '-') { ev_p++; v -= ev_term(); } else return v; }
}
static int sp_math(long *out) {
    static char b[48]; int n = 0, ops = 0;
    for (int i = 0; i < sqlen && n < 46; i++) { u16 c = sq[i]; if (c == 'x' || c == 'X' || c == 0x445 || c == 0x425) c = '*'; if (c > 127) return 0; b[n++] = (char)c; if (c == '+' || c == '-' || c == '*' || c == '/') ops++; }
    b[n] = 0; if (!ops) return 0;
    ev_p = b; ev_err = 0; long v = ev_expr(); while (*ev_p == ' ') ev_p++;
    if (ev_err || *ev_p) return 0; *out = v; return 1;
}
static int calc_str(const char *s, long *out) { ev_p = s; ev_err = 0; long v = ev_expr(); while (*ev_p == ' ') ev_p++; if (ev_err || *ev_p || !*s) return 0; *out = v; return 1; }
static void fmt_long(long v, char *o) { char t[16]; int n = 0, neg = v < 0; if (neg) v = -v; do { t[n++] = '0' + (int)(v % 10); v /= 10; } while (v); int k = 0; if (neg) o[k++] = '-'; while (n) o[k++] = t[--n]; o[k] = 0; }
static void draw_switch(int x, int y, int on) { rrect(x, y, 38, 22, 11, on ? C_ACC : C_BTN, 255); disc(x + (on ? 27 : 11), y + 11, 8, 0xFFFFFF, 255); }
static void draw_panels(void) {
    if (login) return;
    reset_clip();
    int off = pn_off(), x = SW - PNW - 10, y = MBAR_H + 8 + off;
    if (cc_open) {
        int H = 392; shadow(x, y, PNW, H, 22, 1); glass(x, y, PNW, H, 22, gt_wd, ui_light ? 215 : 175, 8); rring(x, y, PNW, H, 22, C_BORDER, 200);
        static const char *const TN[4] = { "Тема", "Звук", "Уведомления", "Поиск" };
        const char *sub[4] = { ui_light ? "Светлая" : "Тёмная", snd_on ? "Включён" : "Выключен", "Открыть", "Spotlight" };
        for (int i = 0; i < 4; i++) {
            int tx = x + 12 + (i % 2) * 160, ty = y + 12 + (i / 2) * 66, on = i == 0 ? !ui_light : i == 1 ? snd_on : 0;
            rrect(tx, ty, 146, 58, 16, on ? C_ACC : C_BTN, on ? 255 : 200);
            disc(tx + 28, ty + 29, 15, on ? 0xFFFFFF : C_ACC, on ? 70 : 60);
                        textb(tx + 52, ty + 10, TN[i], on ? 0xFFFFFF : C_TEXT); text(tx + 52, ty + 32, sub[i], on ? 0xE8F0FF : C_DIM);
        }
        for (int k = 0; k < 2; k++) {
            int sy = y + 150 + k * 52, v = k ? bright : vol;
            text(x + 18, sy, k ? "Яркость" : "Громкость", C_TEXT); text_r(x + PNW - 18, sy, v < 10 ? "  " : "", C_DIM);
            rrect(x + 18, sy + 26, PNW - 36, 10, 5, C_BTN_D, 255); rrect(x + 18, sy + 26, (PNW - 36) * v / 100 < 10 ? 10 : (PNW - 36) * v / 100, 10, 5, C_ACC, 255);
            disc(x + 18 + (PNW - 36) * v / 100, sy + 31, 9, 0xFFFFFF, 255); rring(x + 9 + (PNW - 36) * v / 100, sy + 22, 18, 18, 9, C_ACC, 200);
        }
        text(x + 18, y + 254, "Акцентный цвет", C_TEXT);
        static const u32 AC[6] = { 0xB48CFF, 0x4CE0FF, 0xFFC21A, 0xFF5CE0, 0x3CE08A, 0x16D6D0 };
        for (int i = 0; i < 6; i++) { int cx = x + 40 + i * 50; disc(cx, y + 292, 15, AC[i], 255); if (i == accent_idx) rring(cx - 19, y + 273, 38, 38, 19, C_TEXT, 255); }
        text(x + 18, y + 322, "Обои", C_TEXT);
        static const u32 WP[4][2] = { { 0x1FC8A0, 0xFF6B4A }, { 0xFF7A3C, 0xFF3C8E }, { 0x1AA0FF, 0x20E0D0 }, { 0x6A7090, 0x3A4060 } };
        for (int i = 0; i < 4; i++) { int wx = x + 18 + i * 74; rrect_g(wx, y + 346, 66, 34, 9, WP[i][0], WP[i][1], 255); if (i == wall_idx) rring(wx - 3, y + 343, 72, 40, 11, C_TEXT, 255); }
    }
    if (nc_open) {
        int H = 420; shadow(x, y, PNW, H, 22, 1); glass(x, y, PNW, H, 22, gt_wd, ui_light ? 215 : 175, 8); rring(x, y, PNW, H, 22, C_BORDER, 200);
        char cs[8]; cs[0] = '0' + clk_h / 10; cs[1] = '0' + clk_h % 10; cs[2] = ':'; cs[3] = '0' + clk_m / 10; cs[4] = '0' + clk_m % 10; cs[5] = 0; textbig(x + 20, y + 14, cs, C_TEXT);
        textb(x + 20, y + 62, "Уведомления", C_TEXT); rrect(x + PNW - 100, y + 58, 82, 26, 13, C_BTN, 255); text_c(x + PNW - 100, y + 63, 82, "Очистить", C_TEXT);
        if (!nt_n) { logo(x + PNW / 2 - 24, y + 160, 48); text_c(x, y + 220, PNW, "Нет новых уведомлений", C_DIM); }
        for (int i = 0; i < nt_n && i < 6; i++) {
            int iy = y + 96 + i * 52, mins = (int)((now_ms - nt_ts[i]) / 60000);
            rrect(x + 14, iy, PNW - 28, 46, 14, C_BTN, 220); logo(x + 22, iy + 8, 30);
            text(x + 62, iy + 5, nt_txt[i], C_TEXT);
            { char tb[24]; if (mins < 1) { const char *p = "сейчас"; int k = 0; while (*p) tb[k++] = *p++; tb[k] = 0; } else { fmt_long(mins, tb); int k = 0; while (tb[k]) k++; tb[k++] = ' '; tb[k++] = 0xD0; tb[k++] = 0xBC; tb[k++] = 0xD0; tb[k++] = 0xB8; tb[k++] = 0xD0; tb[k++] = 0xBD; tb[k] = 0; }
              text(x + 62, iy + 25, tb, C_DIM); }
        }
    }
    if (sp_open) {
        int W = 560, sx = SW / 2 - W / 2, sy = 96 + off, list[APP_COUNT], n = sm_list(list); long mv = 0; int mt = sp_math(&mv);
        int rows = (sqlen ? n + mt : 0); if (rows > 7) rows = 7;
        int H = 64 + (rows ? rows * 46 + 12 : 0);
        shadow(sx, sy, W, H, 24, 1); glass(sx, sy, W, H, 24, gt_wd, ui_light ? 225 : 190, 8); rring(sx, sy, W, H, 24, C_ACC, 200);
        rring(sx + 22, sy + 22, 14, 14, 7, C_DIM, 255); line(sx + 33, sy + 33, sx + 39, sy + 39, C_DIM);
        char q[96]; int k = 0; for (int i = 0; i < sqlen; i++) k += u8enc(sq[i], q + k); q[k] = 0;
        if (sqlen) { text(sx + 52, sy + 20, q, C_TEXT); if (blink) rect(sx + 52 + tw(q), sy + 19, 1, 24, C_ACC); }
        else text(sx + 52, sy + 20, "Spotlight: приложение или выражение (2+2*3)", C_DIM);
        int r = 0;
        if (rows) rect(sx + 16, sy + 62, W - 32, 1, C_SEP);
        if (mt && r < rows) { int ry = sy + 70 + r * 46; if (sp_sel == r) rrect(sx + 12, ry, W - 24, 42, 12, C_ACC, 90);
            char o[24]; fmt_long(mv, o); char t[40]; int j = 0; t[j++] = '='; t[j++] = ' '; for (int i = 0; o[i]; i++) t[j++] = o[i]; t[j] = 0;
            disc(sx + 36, ry + 21, 14, C_ACC, 255); textb_c(sx + 22, ry + 11, 28, "=", 0xFFFFFF); textb(sx + 62, ry + 10, t, C_TEXT); r++; }
        for (int i = 0; i < n && r < rows; i++, r++) { int ry = sy + 70 + r * 46; if (sp_sel == r) rrect(sx + 12, ry, W - 24, 42, 12, C_ACC, 90);
            draw_icon(list[i], sx + 20, ry + 5, 32); text(sx + 62, ry + 11, app_label[list[i]], C_TEXT); text_r(sx + W - 24, ry + 11, "приложение", C_DIM); }
    }
}
static void cc_slide(void);
static int panels_click(void) {          /* 1 - клик поглощён */
    int x = SW - PNW - 10, y = MBAR_H + 8;
    if (cc_open) {
        if (!in(mx, my, x, y, PNW, 392)) { if (my < MBAR_H) return 0; panels_close(); return 1; }
        for (int i = 0; i < 4; i++) if (in(mx, my, x + 12 + (i % 2) * 160, y + 12 + (i / 2) * 66, 146, 58)) {
            if (i == 0) set_theme(!ui_light); else if (i == 1) { snd_on ^= 1; vol = snd_on ? 100 : 0; if (snd_on) snd_play(1); } else if (i == 2) open_panel(2); else open_panel(3);
            return 1; }
        for (int k = 0; k < 2; k++) if (in(mx, my, x + 10, y + 168 + k * 52, PNW - 20, 28)) { cc_drag = k + 1; cc_slide(); return 1; }
        for (int i = 0; i < 6; i++) if (in(mx, my, x + 25 + i * 50, y + 277, 30, 30)) { set_accent(i); dirty = 1; return 1; }
        for (int i = 0; i < 4; i++) if (in(mx, my, x + 18 + i * 74, y + 346, 66, 34)) { set_wall(i); return 1; }
        return 1;
    }
    if (nc_open) {
        if (!in(mx, my, x, y, PNW, 420)) { if (my < MBAR_H) return 0; panels_close(); return 1; }
        if (in(mx, my, x + PNW - 100, y + 58, 82, 26)) nt_n = 0;
        return 1;
    }
    if (sp_open) {
        int W = 560, sx = SW / 2 - W / 2, sy = 96, list[APP_COUNT], n = sm_list(list); long mv; int mt = sp_math(&mv);
        if (my < MBAR_H) return 0;
        for (int i = 0; i < n; i++) { int r = i + mt; if (r < 7 && sqlen && in(mx, my, sx + 12, sy + 70 + r * 46, W - 24, 42)) { int a = list[i]; panels_close(); open_app(a); return 1; } }
        if (!in(mx, my, sx, sy, W, 64 + 7 * 46)) panels_close();
        return 1;
    }
    return 0;
}
static void cc_slide(void) {
    int x = SW - PNW - 10, v = (mx - (x + 18)) * 100 / (PNW - 36); if (v < 0) v = 0; if (v > 100) v = 100;
    if (cc_drag == 1) { vol = v; snd_on = v > 0; } else { bright = v < 15 ? 15 : v; }
    dirty = 1;
}
static void sp_key(u16 c) {
    int list[APP_COUNT], n = sm_list(list); long mv; int mt = sp_math(&mv), tot = (sqlen ? n + mt : 0);
    if (c == 27) { panels_close(); return; }
    if (c == K_UP) { if (sp_sel > 0) sp_sel--; }
    else if (c == K_DOWN) { if (sp_sel < tot - 1) sp_sel++; }
    else if (c == '\n' || c == '\r') { int i = sp_sel - mt; if (sqlen && i >= 0 && i < n) { int a = list[i]; panels_close(); open_app(a); } }
    else if (c == '\b') { if (sqlen) sqlen--; sp_sel = 0; }
    else if (c >= 32 && c < 0xE000 && sqlen < 23) { sq[sqlen++] = c; sp_sel = 0; }
    dirty = 1;
}
static void draw_final(void) {
    draw_panels(); draw_warn();
    if (bright < 100) recta(0, 0, SW, SH, 0x000000, (100 - bright) * 3);
}
static void draw_pet_overlay(void) {
    if (login) return;
    int bx, by, bw, bh, ix, iy; pet_geo(&bx, &by, &bw, &bh, &ix, &iy);
    reset_clip();
    if (bh) {
        shadow(bx, by, bw, bh, 14, 0); glass(bx, by, bw, bh, 14, gt_wd, ui_light ? 190 : 110, 7); rring(bx, by, bw, bh, 14, ui_light ? C_BORDER : 0xFFFFFF, 90);
        disc(bx + bw + 4, by + 12, 3, C_BORDER, 200); disc(bx + bw + 10, by + 20, 2, C_BORDER, 200);
        const char *ls[10]; int ll[10]; int n = ai_lines(ai_m[ai_n - 1], 226, ls, ll, 10); if (n > 5) n = 5;
        for (int k = 0; k < n; k++) { char b[160]; int l = ll[k] > 159 ? 159 : ll[k]; for (int z = 0; z < l; z++) b[z] = ls[k][z]; b[l] = 0; text(bx + 14, by + 8 + k * 18, b, C_TEXT); }
    }
    if (pet_open) {
        shadow(ix, iy, 256, 34, 17, 0); glass(ix, iy, 256, 34, 17, gt_wd, ui_light ? 200 : 120, 7); rring(ix, iy, 256, 34, 17, pet_focus ? C_ACC : (ui_light ? C_BORDER : 0xFFFFFF), pet_focus ? 255 : 90);
        char t[200]; int k = 0; for (int i = 0; i < pet_il; i++) k += u8enc(pet_in[i], t + k); t[k] = 0;
        const char *sh = t; while (tw(sh) > 180 && *sh) { u16 c; sh = u8next(sh, &c); }
        if (pet_il) text(ix + 16, iy + 9, sh, C_TEXT); else text(ix + 16, iy + 9, "Спросить Lastep…", C_DIM);
        if (pet_focus && blink) rect(ix + 16 + (pet_il ? tw(sh) : 0), iy + 8, 1, 18, C_ACC);
        disc(ix + 232, iy + 17, 13, C_ACC, pet_il ? 255 : 120);
        tline(ix + 227, iy + 17, ix + 237, iy + 17, 2, 0xFFFFFF); tline(ix + 233, iy + 12, ix + 238, iy + 17, 2, 0xFFFFFF); tline(ix + 233, iy + 22, ix + 238, iy + 17, 2, 0xFFFFFF);
    }
}
#define RC_X (SW - 232)
#define RC_Y (MBAR_H + 112)
static int rec_vis(void) { return rec_n > 5 ? 5 : rec_n; }
static void draw_center_and_recent(void) {
    int cxm = (RAILR + 8 + 216 + RC_X) / 2;
    logo(cxm - 44, MBAR_H + 120, 88); textbig(cxm - twbig("Lastep") / 2, MBAR_H + 218, "Lastep", C_TEXT);
    { const char *v = "LastepOS 1.0"; text(cxm - tw(v) / 2, MBAR_H + 258, v, C_DIM); }
    int sx = cxm - 110, sy = MBAR_H + 290, hov = in(mx, my, sx, sy, 220, 38);
    shadow(sx, sy, 220, 38, 19, 0); glass(sx, sy, 220, 38, 19, gt_wd, ui_light ? 190 : 120, 7); rring(sx, sy, 220, 38, 19, hov ? C_ACC : (ui_light ? C_BORDER : 0xFFFFFF), hov ? 220 : 90);
    rring(sx + 16, sy + 12, 11, 11, 5, C_DIM, 255); line(sx + 24, sy + 21, sx + 29, sy + 26, C_DIM); text(sx + 40, sy + 10, "Поиск Ctrl+Пробел", C_DIM);
    int n = rec_vis(), h = 46 + (n ? n * 38 : 34);
    shadow(RC_X, RC_Y, 216, h, 18, 0); glass(RC_X, RC_Y, 216, h, 18, gt_wd, ui_light ? 170 : 95, 7); rring(RC_X, RC_Y, 216, h, 18, ui_light ? C_BORDER : 0xFFFFFF, 90);
    textb(RC_X + 16, RC_Y + 10, "Недавние", C_TEXT);
    if (!n) text(RC_X + 16, RC_Y + 48, "Пока пусто", C_DIM);
    for (int i = 0; i < n; i++) {
        int ry = RC_Y + 38 + i * 38, vis, run = app_running(rec_app[i], &vis);
        if (in(mx, my, RC_X + 8, ry, 200, 36)) rrect(RC_X + 8, ry, 200, 36, 10, C_ACC, 70);
        draw_icon(rec_app[i], RC_X + 14, ry + 4, 28); text(RC_X + 52, ry + 9, app_label[rec_app[i]], C_TEXT);
        if (run) disc(RC_X + 198, ry + 18, 3, C_ACC, 255);
    }
}
static int desk_click(void) {
    int n = rec_vis();
    for (int i = 0; i < n; i++) if (in(mx, my, RC_X + 8, RC_Y + 38 + i * 38, 200, 36)) { int t = rec_app[i]; open_app(t); return 1; }
    if (in(mx, my, (RAILR + 8 + 216 + RC_X) / 2 - 110, MBAR_H + 290, 220, 38)) { open_panel(3); return 1; }
    return 0;
}
static void draw_widgets(void) {
    int x = RAILR + 8, y = MBAR_H + 24;
    reset_clip();
    draw_center_and_recent();
    shadow(x, y, 216, 112, 18, 0); glass(x, y, 216, 112, 18, gt_wd, ui_light ? 170 : 95, 7); rring(x, y, 216, 112, 18, ui_light ? C_BORDER : 0xFFFFFF, 90);
    char t[8]; t[0] = (char)('0' + clk_h / 10); t[1] = (char)('0' + clk_h % 10); t[2] = ':'; t[3] = (char)('0' + clk_m / 10); t[4] = (char)('0' + clk_m % 10); t[5] = 0;
    textbig(x + 18, y + 12, t, C_TEXT);
    char d[32]; clock_str(d); text(x + 18, y + 54, d, C_TEXT);
    text(x + 18, y + 78, "LastepOS 1.0", C_DIM);
    disc(x + 188, y + 28, 14, C_BORDER, 90); disc(x + 188, y + 28, 2, C_TEXT, 255);
    line(x + 188, y + 28, x + 188 + sin60[clk_m % 60] * 10 / 1000, y + 28 - sin60[(clk_m + 15) % 60] * 10 / 1000, C_TEXT);
    int hm = (clk_h % 12) * 5 + clk_m / 12; line(x + 188, y + 28, x + 188 + sin60[hm % 60] * 7 / 1000, y + 28 - sin60[(hm + 15) % 60] * 7 / 1000, 0xFF9F0A);
    int y2 = y + 124; char b[24], cpu[16]; plat_cpu(cpu); int mb = plat_ram_mb();
    shadow(x, y2, 216, 84, 18, 0); glass(x, y2, 216, 84, 18, gt_wd, ui_light ? 170 : 95, 7); rring(x, y2, 216, 84, 18, ui_light ? C_BORDER : 0xFFFFFF, 90);
    textb(x + 18, y2 + 10, "Система", C_TEXT); text(x + 18, y2 + 32, cpu, C_DIM);
    int k = itoa_(mb, b); b[k++] = ' '; b[k++] = 'M'; b[k++] = 'B'; b[k] = 0; text(x + 18, y2 + 52, "ОЗУ", C_DIM); text_r(x + 198, y2 + 52, b, C_TEXT);
    rrect(x + 70, y2 + 58, 120, 6, 3, C_BORDER, 120); rrect(x + 70, y2 + 58, 40, 6, 3, 0x32D74B, 255);
    pet_draw();
}
static int login_x(int k, int n) { return (SW - n * 130) / 2 + k * 130; }
static void draw_login(void) {
    reset_clip();
    for (int i = 0; i < SW * SH; i++) gfx[i] = wall[i];
    recta(0, 0, SW, SH, 0x000000, ui_light ? 95 : 130);
    char t[8]; t[0] = (char)('0' + clk_h / 10); t[1] = (char)('0' + clk_h % 10); t[2] = ':'; t[3] = (char)('0' + clk_m / 10); t[4] = (char)('0' + clk_m % 10); t[5] = 0;
    textbig(SW / 2 - twbig(t) / 2, 40, t, 0xFFFFFF);
    char d[32]; clock_str(d); text_c(0, 84, SW, d, 0xC8CCE8);
    int n = 0, idx[NUSERS];
    for (int i = 0; i < NUSERS; i++) if (users[i].used) idx[n++] = i;
    static const u32 AV[4] = { 0x6A7088, 0x2F7BFF, 0xE0359A, 0x1FB56A };
    for (int k = 0; k < n; k++) {
        int x = login_x(k, n), i = idx[k], cx = x + 65, on = i == sel_user, hv = in(mx, my, x, 170, 130, 130);
        if (on || hv) rrect(x + 6, 166, 118, 134, 14, 0xFFFFFF, on ? 40 : 22);
        if (is_admin(i)) { rrect(cx - 38, 174, 76, 76, 20, 0xFFC83A, 255); rrect(cx - 35, 177, 70, 70, 17, 0xFFF3C8, 255); logo(cx - 33, 179, 66); if (on) rring(cx - 41, 171, 82, 82, 23, 0xFFFFFF, 255); }
        else { disc(cx, 212, 34, AV[i & 3], 255);
        if (on) rring(cx - 38, 174, 76, 76, 38, C_ACC, 255);
        disc(cx, 202, 9, 0xFFFFFF, 230); rrect(cx - 18, 216, 36, 24, 12, 0xFFFFFF, 230); }
        textb_c(x, 258, 130, users[i].name, on ? 0xFFFFFF : 0xC8CCE8);
        text_c(x, 278, 130, is_admin(i) ? "администратор" : users[i].hash ? "защищён паролем" : "без пароля", is_admin(i) ? 0xFFD66A : 0xD6DAF0);
    }
    if (sel_user < 0) text_c(0, 330, SW, "Выберите пользователя", 0xC8CCE8);
    else if (users[sel_user].hash) {
        rrect(SW / 2 - 120, 322, 240, 36, 18, 0x0A0B14, 220); rring(SW / 2 - 120, 322, 240, 36, 18, pw_err ? 0xFF5A4A : C_ACC, 255);
        if (!pw_len) text_c(SW / 2 - 120, 331, 240, "Пароль", 0xD6DAF0);
        for (int j = 0; j < pw_len; j++) disc(SW / 2 - 98 + j * 12, 340, 4, 0xFFFFFF, 255);
        if (blink && pw_len < 23) rect(SW / 2 - 98 + pw_len * 12, 332, 1, 16, C_ACC);
        button(SW / 2 - 45, 372, 90, 32, "Войти", 0, 1);
        if (pw_err) text_c(0, 414, SW, "Неверный пароль", 0xFF6A5A);
    }
    rrect(SW / 2 - 130, SH - 64, 114, 32, 16, C_BTN, 230); rring(SW / 2 - 130, SH - 64, 114, 32, 16, C_BORDER, 255);
    text_c(SW / 2 - 130, SH - 56, 114, "Перезагрузка", 0xFFFFFF);
    rrect(SW / 2 + 16, SH - 64, 104, 32, 16, 0xE8453C, 255); text_c(SW / 2 + 16, SH - 56, 104, "Выключение", 0xFFFFFF);
    text_c(0, SH - 96, SW, "Новых пользователей создаёт администратор (Lastep): терминал, useradd имя пароль", 0xD6DAF0);
}
static void draw_app(Win *w, int active);
static void draw_window(int i, int active) {
    Win *w = &wins[i];
    reset_clip();
    shadow(w->x, w->y, w->w, w->h, 4, 1);
    if (active) for (int k = 1; k <= 7; k++) rring(w->x - k, w->y - k, w->w + 2 * k, w->h + 2 * k, 4 + k, C_ACC, 110 / k);
    set_clip(w->x, w->y + BORDER + TITLE_H, w->x + w->w, w->y + w->h);
    rrect(w->x, w->y, w->w, w->h, 4, C_FACE, 255);
    reset_clip();
    glass_gen(w->x, w->y, w->w, BORDER + TITLE_H, 4, 1, ui_light ? 0xF6F7FF : 0x20223A, active ? 150 : 215, 5);
    for (int r = 2; r < (BORDER + TITLE_H) / 2 + 2; r++) recta(w->x + 4, w->y + r, w->w - 8, 1, 0xFFFFFF, (ui_light ? 110 : 40) - r * (ui_light ? 110 : 40) / ((BORDER + TITLE_H) / 2 + 2));
    recta(w->x + 1, w->y + BORDER + TITLE_H, w->w - 2, 1, C_BORDER, 200);
    rring(w->x, w->y, w->w, w->h, 4, active ? C_ACC : C_BORDER, active ? 170 : 255);
    int hb = tl_hit(w, mx, my);
    for (int b = 0; b < 3; b++) {
        int cx = tl_bx(w, b) + 12, cy = w->y + 15, h = hb == b;
        u32 col = b == 0 ? 0xFF6B4A : b == 1 ? 0xFFC247 : 0x1FC8A0;
        if (!active && !h) col = ui_light ? 0xD2C9B6 : 0x3A5058;
        int pw = h ? 26 : 20, ph = h ? 12 : 8; rrect(cx - pw / 2, cy - ph / 2, pw, ph, ph / 2, col, 255); rrect(cx - pw / 2 + 3, cy - ph / 2 + 1, pw - 6, ph / 2, ph / 4, 0xFFFFFF, 110);
        if (h) { u32 k = 0x1A1A1A; if (b == 0) { line(cx - 3, cy - 3, cx + 3, cy + 3, k); line(cx - 3, cy + 3, cx + 3, cy - 3, k); } else if (b == 1) rect(cx - 3, cy, 7, 1, k); else rring(cx - 3, cy - 3, 7, 7, 1, k, 255); }
    }
    int gx0 = w->x + w->w / 2 - 44, gx1 = w->x + w->w / 2 + 44;
    rrect(w->x + 12, w->y + 10, 11, 11, 4, active ? C_ACC : C_DIM, 255); rrect(w->x + 15, w->y + 13, 5, 5, 2, 0xFFFFFF, 160);
    if (active) rrect(w->x + 24, w->y + BORDER + TITLE_H - 2, 40, 3, 1, C_ACC, 255);
    set_clip(w->x + 28, w->y, gx0, w->y + 30);
    textb(w->x + 28, w->y + 7, cur_name(), is_admin(cur_user) ? 0xE0A000 : active ? C_TEXT : C_DIM);
    int rw = w->x + w->w - 14 - gx1;
    const char *tt = w->title;
    if (twb(tt) > rw) tt = app_label[w->type];
    if (twb(tt) <= rw) { set_clip(gx1, w->y, w->x + w->w - 6, w->y + 30); textb(w->x + w->w - 14 - twb(tt), w->y + 7, tt, active ? C_TEXT : C_DIM); }
    reset_clip();
    { int cx_, cy_, cw_, ch_; client_rect(w, &cx_, &cy_, &cw_, &ch_);
      for (int yy = cy_ + 12; yy < cy_ + ch_ - 4; yy += 24) for (int xx = cx_ + 12; xx < cx_ + cw_ - 4; xx += 24) recta(xx, yy, 2, 2, C_ACC, ui_light ? 26 : 34); }
    draw_app(w, active);
    reset_clip();
    rrect(w->x - 6, w->y + 14, 4, w->h - 28, 2, active ? C_ACC : C_BORDER, active ? 255 : 160);
    hud_corners(w->x - 3, w->y - 3, w->w + 6, w->h + 6, 16, active ? C_ACC : C_BORDER, active ? 255 : 150);
    if (active) { recta(w->x + 1, w->y + BORDER + TITLE_H - 1, w->w - 2, 3, C_ACC, 90); recta(w->x + 1, w->y + BORDER + TITLE_H, w->w - 2, 1, mix(C_ACC, 0xFFFFFF, 190), 255); }
    { u32 mg = 0xFF3CC8; int on_ = active ? 255 : 120;      /* неоновый маджента-контур по диагонали */
      recta(w->x + w->w - 30, w->y - 3, 30, 2, mg, on_); recta(w->x + w->w + 1, w->y - 3, 2, 30, mg, on_);
      recta(w->x - 3, w->y + w->h + 1, 30, 2, mg, on_); recta(w->x - 3, w->y + w->h - 28, 2, 30, mg, on_);
      if (active) { recta(w->x + w->w - 30, w->y - 5, 30, 2, mg, 70); recta(w->x - 3, w->y + w->h + 3, 30, 2, mg, 70); } }
}

/* ================= содержимое приложений ================= */
#define MC 22
#define MY0 44
static void lcd(int x, int y, int v) {
    char b[8]; if (v < 0) v = 0; if (v > 999) v = 999;
    b[0] = (char)('0' + v / 100); b[1] = (char)('0' + v / 10 % 10); b[2] = (char)('0' + v % 10); b[3] = 0;
    rrect(x, y, 48, 26, 6, 0x1E1E24, 255);
    text_f(&F_MONO, x + 12, y + 5, b, 0xFF5A4A);
}
static const u32 mine_col[9] = { 0, 0x4FA0FF, 0x3CD070, 0xFF5A4A, 0xA08AFF, 0xFF8A5A, 0x30D0D0, 0xEEEEEE, 0xAAAAAA };

static void draw_note_text(NoteSt *n, int tx, int ty, int cols, int rows) {
    /* раскладка: перенос по cols; ищем строку курсора и сдвигаем окно просмотра */
    int r = 0, c = 0, crow = 0;
    for (int i = 0; i <= n->len; i++) {
        if (i == n->pos) crow = r;
        if (i == n->len) break;
        u16 ch = n->text[i];
        if (ch == '\n') { r++; c = 0; } else { c++; if (c >= cols) { r++; c = 0; } }
    }
    int top = crow >= rows ? crow - rows + 1 : 0;
    r = 0; c = 0;
    for (int i = 0; i <= n->len; i++) {
        if (i == n->pos && blink && r >= top && r < top + rows) rect(tx + c * 8, ty + (r - top) * 16 + 1, 1, 14, C_ACC);
        if (i == n->len) break;
        u16 ch = n->text[i];
        if (ch == '\n') { r++; c = 0; continue; }
        if (r >= top && r < top + rows) glyph(tx + c * 8, ty + (r - top) * 16, ch, C_TEXT);
        c++; if (c >= cols) { r++; c = 0; }
    }
}

static const char *const WEB_NAME[9] = { "home", "apps", "games", "users", "term", "run", "tech", "keys", "faq" };
static const char *const WEB_HTML[9] = {
 "<h1>LastepOS 1.0</h1><p>"
 "Операционная система, написанная с нуля: свой загрузчик, ядро на C и графическая оболочка. Оформление Liquid Glass в духе macOS: матовое стекло с бликами, строка меню сверху и док внизу по центру. 20 приложений и игры, в том числе 3D.</p>"
 "<hr><h2>Главное</h2><ul><li><b>20 приложений</b> - от терминала до Craft и Лабиринта 3D</li><li><b>Пользователи с паролями</b>"
 " - экран входа, Guest и Lastep</li><li><b>Файлы после перезагрузки</b> - запись на IDE-диск</li><li><b>Программы .exe</b> - свой формат LEXE</li><li>"
 "<b>Звуки системы</b> через PC-динамик</li><li><b>Две темы</b> - светлая и тёмная, четыре цвета акцента</li><li><b>Этот браузер</b>"
 " - тот же сайт, что и в интернете</li></ul><h2>Цифры</h2><ul><li>800x600, графика VBE</li><li>ISO около 1,5 МБ</li><li>0 внешних библиотек</li></ul>"
 "<p><a href=\"#home\">Главная</a> | <a href=\"#apps\">Приложения</a> | <a href=\"#games\">Игры</a> | <a href=\"#users\">Пользователи</a> | <a href=\"#term\">"
 "Команды</a> | <a href=\"#run\">Запуск</a> | <a href=\"#tech\">Устройство</a> | <a href=\"#keys\">Клавиши</a> | <a href=\"#faq\">Вопросы</a></p>",
 "<h1>20 приложений</h1><p>"
 "Всё запускается из дока или меню Пуск с поиском. Окна двигаются, сворачиваются и разворачиваются кнопками по центру заголовка.</p><ul><li><b>"
 "Терминал</b> - 35+ команд, история, запуск .exe</li><li><b>Проводник</b> - открыть, копировать, удалить</li><li><b>Браузер</b>"
 " - страницы .html, этот сайт</li><li><b>Блокнот</b> - поиск Ctrl+F, сохранение</li><li><b>Калькулятор</b> - мышь и клавиатура</li><li><b>Paint</b>"
 " - кисть, фигуры, заливка, отмена</li><li><b>Пианино</b> - звук через PC-динамик</li><li><b>Часы</b> - циферблат и секундомер</li><li><b>Календарь</b>"
 " - листание месяцев</li><li><b>Диспетчер задач</b> - окна, CPU, память</li><li><b>Настройки</b> - обои, акцент, звуки, тема</li><li><b>О системе</b>"
 "</li></ul><h2>Игры</h2><p>Смотрите страницу Игры: Craft, Лабиринт 3D, Змейка, Сапёр, 2048, Память, Пинг-понг, Крестики-нолики.</p><p><a href=\"#home\">"
 "Главная</a> | <a href=\"#apps\">Приложения</a> | <a href=\"#games\">Игры</a> | <a href=\"#users\">Пользователи</a> | <a href=\"#term\">Команды</a> |"
 " <a href=\"#run\">Запуск</a> | <a href=\"#tech\">Устройство</a> | <a href=\"#keys\">Клавиши</a> | <a href=\"#faq\">Вопросы</a></p>",
 "<h1>Игры</h1><h2>Лабиринт 3D</h2><p>"
 "Вид от первого лица, рейкастинг на целых числах без FPU. Соберите 7 кристаллов, потом откроется золотая дверь выхода. Есть мини-карта и таймер. W S вперёд-назад, A D поворот, Q E шаг вбок, N заново.</p>"
 "<h2>Craft</h2><p>"
 "Песочница в стиле Minecraft: мир 96x40 блоков, пещеры, руда, деревья, день и ночь. ЛКМ ломает блок, ПКМ ставит, 1-7 выбор блока, C крафт досок из дерева.</p>"
 "<h2>Остальные</h2><ul><li><b>Змейка</b> - стрелки или WASD, P пауза</li><li><b>Сапёр</b> - ПКМ ставит флажок</li><li><b>2048</b>"
 " - стрелки, N заново</li><li><b>Память</b> - найдите 8 пар карточек</li><li><b>Пинг-понг</b> - мышь или W S, игра до 7</li><li><b>Крестики-нолики</b>"
 " - компьютер играет идеально</li></ul><p><a href=\"#home\">Главная</a> | <a href=\"#apps\">Приложения</a> | <a href=\"#games\">Игры</a> | <a href=\"#users\">"
 "Пользователи</a> | <a href=\"#term\">Команды</a> | <a href=\"#run\">Запуск</a> | <a href=\"#tech\">Устройство</a> | <a href=\"#keys\">Клавиши</a> |"
 " <a href=\"#faq\">Вопросы</a></p>",
 "<h1>Пользователи</h1><p>"
 "При загрузке показывается экран входа. В заголовке каждого окна слева написано имя вошедшего пользователя, по центру кнопки круг (закрыть), квадрат (свернуть), треугольник (развернуть), справа название программы.</p>"
 "<h2>Учётные записи</h2><ul><li><b>Guest</b> - без пароля</li><li><b>Lastep</b> - пароль lastep</li></ul><h2>Команды терминала</h2><ul><li>"
 "users - список пользователей</li><li>useradd имя пароль - создать</li><li>passwd новый - сменить свой пароль</li><li>userdel имя - удалить</li><li>"
 "logout - выйти, whoami - кто я</li></ul><h2>Важно</h2><p>"
 "Пароли хранятся на диске в виде простого хеша: это учебная защита, не настоящая безопасность. Файлы общие для всех пользователей.</p><p>"
 "<a href=\"#home\">Главная</a> | <a href=\"#apps\">Приложения</a> | <a href=\"#games\">Игры</a> | <a href=\"#users\">Пользователи</a> | <a href=\"#term\">"
 "Команды</a> | <a href=\"#run\">Запуск</a> | <a href=\"#tech\">Устройство</a> | <a href=\"#keys\">Клавиши</a> | <a href=\"#faq\">Вопросы</a></p>",
 "<h1>Команды терминала</h1><ul><li>help, cls, echo, ls, cat, rm</li><li>touch, cp, mv, wc, grep, sh</li><li>"
 "calc 6 * 7, time, date, uptime, mem, ver</li><li>whoami, hostname, neofetch, history, theme 0-3</li><li>run имя.exe или просто имя.exe</li><li>"
 "users, useradd, passwd, userdel, logout</li><li>craft, memory, pong, maze - запуск игр</li><li>start web - открыть браузер</li><li>"
 "reboot, shutdown</li></ul><p>Скрипты: создайте файл с командами по одной в строке и запустите командой sh имя.</p><p><a href=\"#home\">Главная</a> |"
 " <a href=\"#apps\">Приложения</a> | <a href=\"#games\">Игры</a> | <a href=\"#users\">Пользователи</a> | <a href=\"#term\">Команды</a> | <a href=\"#run\">"
 "Запуск</a> | <a href=\"#tech\">Устройство</a> | <a href=\"#keys\">Клавиши</a> | <a href=\"#faq\">Вопросы</a></p>",
 "<h1>Запуск в VirtualBox</h1><ul><li>Создайте виртуальную машину: тип Other, ОЗУ от 16 МБ (лучше 64)</li><li>"
 "Вставьте LastepOS.iso в оптический привод, загрузитесь с него</li><li>"
 "Для сохранения файлов и паролей подключите виртуальный диск к IDE-контроллеру</li><li>В терминале выполните hello.exe</li></ul><h2>Внимание</h2><p>"
 "Система пишет на диск с самого начала и затирает его содержимое. SATA не поддерживается.</p><h2>Программы .exe</h2><p>"
 "Формат LEXE: код по адресу 0x200000, до 1900 байт. Готовые: hello.exe, primes.exe, dice.exe. Windows-программы (PE) не запускаются.</p><p>"
 "<a href=\"#home\">Главная</a> | <a href=\"#apps\">Приложения</a> | <a href=\"#games\">Игры</a> | <a href=\"#users\">Пользователи</a> | <a href=\"#term\">"
 "Команды</a> | <a href=\"#run\">Запуск</a> | <a href=\"#tech\">Устройство</a> | <a href=\"#keys\">Клавиши</a> | <a href=\"#faq\">Вопросы</a></p>",
 "<h1>Как устроено</h1><h2>Загрузка</h2><p>Сектор на NASM читает ядро через BIOS, включает VBE 800x600 и переходит в 32-битный защищённый режим.</p><h2>"
 "Ядро</h2><ul><li>C без libc, опрос устройств без прерываний</li><li>PS/2 мышь и клавиатура, таймер PIT, часы RTC, диск ATA PIO</li><li>"
 "Выключение через порты VirtualBox и QEMU</li></ul><h2>Оболочка</h2><ul><li>Отрисовка в буфер, размытие стекла, тени, шрифт Inter</li><li>"
 "Две темы и четыре цвета акцента</li><li>Звуки через PIT и PC-динамик</li></ul><h2>3D</h2><p>"
 "Лабиринт 3D считает лучи по алгоритму DDA в целых числах, а синус берёт из таблицы, поэтому FPU не нужен.</p><p><a href=\"#home\">Главная</a> |"
 " <a href=\"#apps\">Приложения</a> | <a href=\"#games\">Игры</a> | <a href=\"#users\">Пользователи</a> | <a href=\"#term\">Команды</a> | <a href=\"#run\">"
 "Запуск</a> | <a href=\"#tech\">Устройство</a> | <a href=\"#keys\">Клавиши</a> | <a href=\"#faq\">Вопросы</a></p>",
 "<h1>Горячие клавиши</h1><h2>Система</h2><ul><li>Win или Ctrl+Esc - меню Пуск, дальше можно сразу печатать</li><li>"
 "Alt+Tab - следующее окно, Alt+F4 - закрыть окно</li><li>Alt+Shift или Ctrl+Shift - раскладка EN/RU</li><li>Esc - закрыть меню</li></ul><h2>"
 "Приложения</h2><ul><li>Блокнот: Ctrl+S, Ctrl+N, Ctrl+F</li><li>Paint: Ctrl+Z отменить, C очистить</li><li>Craft: A D W, ЛКМ/ПКМ, 1-7, C</li><li>"
 "Лабиринт 3D: W S A D Q E</li><li>Пианино: A S D F G H J K L - белые, W E T Y U O P - чёрные</li><li>"
 "Браузер: стрелки прокручивают, Backspace - назад</li></ul><p><a href=\"#home\">Главная</a> | <a href=\"#apps\">Приложения</a> | <a href=\"#games\">Игры</a>"
 " | <a href=\"#users\">Пользователи</a> | <a href=\"#term\">Команды</a> | <a href=\"#run\">Запуск</a> | <a href=\"#tech\">Устройство</a> | <a href=\"#keys\">"
 "Клавиши</a> | <a href=\"#faq\">Вопросы</a></p>",
 "<h1>Вопросы и ответы</h1><h2>Почему пропадают файлы?</h2><p>"
 "Файлы и пароли сохраняются только если к виртуальной машине подключён диск на IDE-контроллере.</p><h2>Можно ли запустить Windows-программу?</h2><p>"
 "Нет. Поддерживается собственный формат LEXE.</p><h2>Нет звука</h2><p>"
 "Звук идёт через PC-динамик. VirtualBox и многие эмуляторы его не воспроизводят, на реальном железе он работает. Звуки можно выключить в Настройках.</p>"
 "<h2>Как сменить оформление?</h2><p>Настройки: обои, цвет акцента, светлая или тёмная тема.</p><h2>Забыл пароль</h2><p>"
 "Войдите как Lastep (администратор) и создайте нового пользователя командой useradd.</p><p><a href=\"#home\">Главная</a> | <a href=\"#apps\">Приложения</a> |"
 " <a href=\"#games\">Игры</a> | <a href=\"#users\">Пользователи</a> | <a href=\"#term\">Команды</a> | <a href=\"#run\">Запуск</a> | <a href=\"#tech\">"
 "Устройство</a> | <a href=\"#keys\">Клавиши</a> | <a href=\"#faq\">Вопросы</a></p>"
};

static struct { int w, x, y, wd, ht; char href[24]; } wlinks[48]; static int nwl;
static char webbuf[FSIZE * 3 + 8];
static const char *web_source(WebSt *ws) {
    if (ws->fid >= 0 && fs[ws->fid].used) {
        int n = 0;
        for (int i = 0; i < fs[ws->fid].len && n < FSIZE * 3; i++) n += u8enc(fs[ws->fid].text[i], webbuf + n);
        webbuf[n] = 0; return webbuf;
    }
    return WEB_HTML[ws->page < 0 || ws->page > 8 ? 0 : ws->page];
}
/* упрощённый HTML: h1 h2 p ul li b a br hr; возвращает высоту страницы */
static int web_render(int widx, const char *p, int x0, int y0, int wd, int ht, int scroll) {
    int x = x0, y = 0, bold = 0, head = 0, space = 0, right = x0 + wd, inlink = 0;
    char href[24]; href[0] = 0;
    #define NEWLINE() do { if (x > x0) y += head == 1 ? 26 : 20; x = x0; } while (0)
    while (*p) {
        if (*p == '<') {
            char tag[12]; int k = 0; const char *q = p + 1;
            while (*q && *q != '>' && *q != ' ' && k < 11) { char c = *q++; tag[k++] = (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c; }
            tag[k] = 0;
            const char *end = q; while (*end && *end != '>') end++;
            if (str_eq(tag, "h1") || str_eq(tag, "h2")) { NEWLINE(); y += 6; head = tag[1] - '0'; }
            else if (str_eq(tag, "/h1") || str_eq(tag, "/h2")) { NEWLINE(); head = 0; y += 4; }
            else if (str_eq(tag, "p")) { NEWLINE(); y += 4; }
            else if (str_eq(tag, "/p") || str_eq(tag, "br") || str_eq(tag, "/li")) NEWLINE();
            else if (str_eq(tag, "li")) { NEWLINE(); x = x0 + 18; int sy = y0 + y - scroll; if (sy > y0 - 20 && sy < y0 + ht) disc(x0 + 8, sy + 9, 2, C_ACC, 255); }
            else if (str_eq(tag, "hr")) { NEWLINE(); int sy = y0 + y - scroll + 6; if (sy > y0 && sy < y0 + ht) hline(x0, sy, wd, C_SEP); y += 14; }
            else if (str_eq(tag, "b")) bold = 1; else if (str_eq(tag, "/b")) bold = 0;
            else if (str_eq(tag, "a")) {
                const char *h = q; int found = 0;
                while (h < end) { if (h[0] == 'h' && h[1] == 'r' && h[2] == 'e' && h[3] == 'f' && h[4] == '=') { found = 1; h += 5; break; } h++; }
                if (found) { if (*h == '"') h++; int n = 0; while (h < end && *h != '"' && n < 23) href[n++] = *h++; href[n] = 0; inlink = 1; }
            }
            else if (str_eq(tag, "/a")) { inlink = 0; href[0] = 0; }
            p = *end ? end + 1 : end; continue;
        }
        if (*p == ' ' || *p == '\n' || *p == '\t') { space = 1; p++; continue; }
        char word[72]; int n = 0;
        while (*p && *p != ' ' && *p != '\n' && *p != '\t' && *p != '<' && n < 68) word[n++] = *p++;
        word[n] = 0;
        const Font *f = (bold || head) ? &F_BOLD : &F_UI;
        int w = tw_f(f, word), sp = (space && x > x0) ? 4 : 0;
        if (x > x0 && x + sp + w > right) { y += head == 1 ? 26 : 20; x = x0; sp = 0; }
        x += sp; space = 0;
        int sy = y0 + y - scroll;
        if (sy > y0 - 20 && sy < y0 + ht) {
            u32 col = inlink ? C_ACC : head ? (head == 1 ? C_ACC : C_TEXT) : C_TEXT;
            text_f(f, x, sy, word, col);
            if (inlink) { hline(x, sy + 17, w, C_ACC); if (nwl < 48) { wlinks[nwl].w = widx; wlinks[nwl].x = x; wlinks[nwl].y = sy; wlinks[nwl].wd = w; wlinks[nwl].ht = 18; str_cpy(wlinks[nwl].href, href, 24); nwl++; } }
        }
        x += w;
    }
    #undef NEWLINE
    return y + 30;
}
static void web_go(Win *w, const char *href) {
    WebSt *ws = &w->u.web; int np = -1, nf = -1;
    if (href[0] == '#') { for (int i = 0; i < 9; i++) if (str_eq(href + 1, WEB_NAME[i])) np = i; }
    else nf = fs_find(href);
    if (np < 0 && nf < 0) return;
    if (ws->hn < 8) ws->hist[ws->hn++] = ws->fid >= 0 ? 100 + ws->fid : ws->page;
    ws->page = np; ws->fid = nf; ws->scroll = 0;
}
static void web_back(WebSt *ws) {
    if (!ws->hn) return;
    int h = ws->hist[--ws->hn];
    if (h >= 100) { ws->fid = h - 100; ws->page = -1; } else { ws->fid = -1; ws->page = h; }
    ws->scroll = 0;
}
static void web_scroll(Win *w, int d, int ch) {
    WebSt *ws = &w->u.web; int mx_ = ws->content_h - (ch - 52); if (mx_ < 0) mx_ = 0;
    ws->scroll += d; if (ws->scroll > mx_) ws->scroll = mx_; if (ws->scroll < 0) ws->scroll = 0;
}
static int open_web_file(int fid) {
    int i = open_app(APP_WEB);
    if (i < 0) return -1;
    wins[i].u.web.fid = fid; wins[i].u.web.page = -1;
    return i;
}
static void draw_app(Win *w, int active) {
    (void)active;
    int cx, cy, cw, ch; client_rect(w, &cx, &cy, &cw, &ch);
    set_clip(cx, cy, cx + cw, cy + ch);
    switch (w->type) {
    case APP_TERM: {
        TermSt *t = &w->u.t;
        rrect(cx + 8, cy + 4, cw - 16, ch - 12, 8, 0x1D1E26, 255);
        for (int r = 0; r < TROWS; r++) for (int c = 0; c < TCOLS; c++) {
            u16 g = t->cell[r][c];
            if (g > ' ') glyph(cx + 16 + c * 8, cy + 8 + r * 16, g, t->fg);
        }
        if (blink) rect(cx + 16 + t->cx * 8, cy + 8 + t->cy * 16 + 13, 8, 2, t->fg);
        break; }
    case APP_CALC: {
        CalcSt *c = &w->u.c;
        rrect(cx + 12, cy + 10, cw - 24, 64, 10, 0x080910, 255); rring(cx + 12, cy + 10, cw - 24, 64, 10, C_ACC, 120);
        char b[16]; if (c->err) { b[0] = 'E'; b[1] = 'r'; b[2] = 'r'; b[3] = 0; } else itoa_(c->cur, b);
        textbig(cx + cw - 24 - twbig(b), cy + 26, b, 0xFFFFFF);
        for (int i = 0; i < CALC_NB; i++) {
            int bx, by, bw, bh; calc_rect(i, &bx, &by, &bw, &bh);
            int code = calc_btn[i].code;
            int op = code >= 10 && code <= 14, fn = code >= 15;
            u32 c0 = op ? mix(C_ACC, 0xFFFFFF, 40) : fn ? 0x4A4F78 : C_BTN, c1 = op ? C_ACC_D : fn ? 0x363A5E : C_BTN_D;
            rrect_g(cx + bx, cy + by, bw, bh, 9, c0, c1, 255);
            if (!op && !fn) rring(cx + bx, cy + by, bw, bh, 9, C_BORDER, 255);
            text_c(cx + bx, cy + by + 11, bw, calc_btn[i].l, op ? 0xFFFFFF : C_TEXT);
        }
        break; }
    case APP_NOTE: {
        NoteSt *n = &w->u.n;
        button(cx + 8, cy + 6, 100, 26, "Сохранить", 0, 1); button(cx + 116, cy + 6, 80, 26, "Новый", 0, 0);
        text_r(cx + cw - 12, cy + 11, "Ctrl+S", C_DIM);
        panel(cx + 8, cy + 42, cw - 16, ch - 42 - 38, C_FIELD);
        draw_note_text(n, cx + 18, cy + 50, (cw - 36) / 8, (ch - 42 - 38 - 16) / 16);
        { int ln = 1, col = 1; for (int i = 0; i < n->pos; i++) { if (n->text[i] == '\n') { ln++; col = 1; } else col++; }
          char s[16]; int k = 0; const char *p = "Стр "; while (*p) s[k++] = *p++; k += itoa_(ln, s + k); s[k++] = ':'; k += itoa_(col, s + k); s[k] = 0;
          text(cx + 12, cy + ch - 28, s, C_DIM); itoa_(n->len, s); text(cx + 110, cy + ch - 28, s, C_DIM); text(cx + 110 + tw(s) + 4, cy + ch - 28, "симв.", C_DIM); }
        if (n->finding) { rrect(cx + 8, cy + ch - 34, cw - 16, 28, 8, C_BTN, 255); rring(cx + 8, cy + ch - 34, cw - 16, 28, 8, C_ACC, 255);
          char qb[64]; int k = 0; for (int i = 0; i < n->qlen; i++) k += u8enc(n->q[i], qb + k); qb[k] = 0;
          text(cx + 18, cy + ch - 28, "Поиск:", C_ACC); text(cx + 74, cy + ch - 28, qb, C_TEXT); text_r(cx + cw - 18, cy + ch - 28, "Enter - далее, Esc - выход", C_DIM); }
        else if (n->msg && now_ms < n->msg_until) text_r(cx + cw - 12, cy + ch - 28, n->msg == 1 ? "Сохранено" : "Нет места", n->msg == 1 ? 0x1E9E3C : 0xE5342B);
        break; }
    case APP_ABOUT:
        draw_icon(APP_ABOUT, cx + 24, cy + 22, 56);
        textb(cx + 102, cy + 18, "LastepOS 1.0", C_TEXT);
        text(cx + 102, cy + 42, "Учебная операционная система", C_TEXT);
        text(cx + 102, cy + 62, "x86, защищённый режим, VBE 800x600", C_DIM);
        text(cx + 102, cy + 80, "Ядро и оболочка написаны на C", C_DIM);
        text(cx + 102, cy + 98, "26 приложений и помощник Lastep AI", C_DIM);
        button(cx + cw / 2 - 40, cy + ch - 44, 80, 28, "OK", 0, 1);
        break;
    case APP_PAINT: {
        static const char *const tn[7] = { "Кисть", "Ластик", "Заливка", "Линия", "Рамка", "Овал", "Пипетка" };
        for (int i = 0; i < 7; i++) button(cx + 8 + i * 62, cy + 6, 60, 22, tn[i], p_tool == i, 0);
        for (int i = 0; i < 16; i++) {
            rrect(cx + 8 + i * 24, cy + 32, 22, 16, 4, vga_pal[i], 255);
            rring(cx + 8 + i * 24, cy + 32, 22, 16, 4, i == p_col ? C_ACC : C_BORDER, 255);
            if (i == p_col) rring(cx + 7 + i * 24, cy + 31, 24, 18, 5, C_ACC, 255);
        }
        static const char *const sn[3] = { "1", "3", "6" };
        for (int i = 0; i < 3; i++) button(cx + 8 + i * 28, cy + 54, 26, 22, sn[i], (p_size == 1 && i == 0) || (p_size == 3 && i == 1) || (p_size == 6 && i == 2), 0);
        button(cx + 98, cy + 54, 90, 22, "Отменить", 0, 0); button(cx + 194, cy + 54, 90, 22, "Очистить", 0, 0);
        for (int y = 0; y < PH; y++) { int yy = cy + 80 + y; if (yy < cly0 || yy >= cly1) continue;
            for (int x = 0; x < PW; x++) { int xx = cx + 8 + x; if (xx >= clx0 && xx < clx1) gfx[yy * SW + xx] = vga_pal[cv[y * PW + x] & 15]; } }
        rring(cx + 7, cy + 79, PW + 2, PH + 2, 2, C_BORDER, 255);
        break; }
    case APP_MINES: {
        MineSt *m = &w->u.m;
        lcd(cx + 8, cy + 8, 10 - m->flags);
        int el = !m->placed ? 0 : (int)(((m->state ? m->t_end : now_ms) - m->t0) / 1000);
        lcd(cx + cw - 56, cy + 8, el);
        int sx = cx + cw / 2, sy = cy + 21;
        disc(sx, sy, 13, 0xFFD43B, 255); rring(sx - 13, sy - 13, 26, 26, 13, 0xB8860B, 255);
        if (m->state == 2) { line(sx - 6, sy - 4, sx - 3, sy - 1, 0); line(sx - 6, sy - 1, sx - 3, sy - 4, 0); line(sx + 3, sy - 4, sx + 6, sy - 1, 0); line(sx + 3, sy - 1, sx + 6, sy - 4, 0); hline(sx - 4, sy + 6, 9, 0); }
        else if (m->state == 1) { rect(sx - 7, sy - 4, 5, 3, 0); rect(sx + 2, sy - 4, 5, 3, 0); hline(sx - 4, sy + 5, 9, 0); }
        else { rect(sx - 5, sy - 4, 2, 3, 0); rect(sx + 3, sy - 4, 2, 3, 0); hline(sx - 3, sy + 5, 7, 0); }
        for (int i = 0; i < 81; i++) {
            int x = cx + 8 + (i % 9) * MC, y = cy + MY0 + (i / 9) * MC;
            if (m->st[i] == 1) {
                rect(x, y, MC, MC, 0x232640); rect(x, y, MC, 1, 0x1A1C30); rect(x, y, 1, MC, 0x1A1C30);
                if (m->mine[i]) { rect(x, y, MC, MC, 0xFF8A80); disc(x + 11, y + 11, 5, 0x20202A, 255); }
                else if (m->cnt[i]) { char b[2] = { (char)('0' + m->cnt[i]), 0 }; textb_c(x, y + 2, MC, b, mine_col[m->cnt[i]]); }
            } else {
                rrect_g(x + 1, y + 1, MC - 2, MC - 2, 4, 0x5A6194, 0x3A3F68, 255);
                if (m->st[i] == 2) { rect(x + 10, y + 5, 2, 12, 0x30303A); rect(x + 12, y + 5, 6, 5, 0xE5342B); }
                else if (m->state == 2 && m->mine[i]) disc(x + 11, y + 11, 4, 0x20202A, 255);
            }
        }
        break; }
    case APP_SNAKE: {
        SnakeSt *s = &w->u.s;
        char b[16]; itoa_(s->score, b);
        text(cx + 12, cy + 4, "Счёт:", C_DIM); textb(cx + 56, cy + 4, b, C_TEXT);
        { char bb[16]; itoa_(snake_best, bb); text(cx + 110, cy + 4, "Рекорд:", C_DIM); textb(cx + 170, cy + 4, bb, C_TEXT); }
        text_r(cx + cw - 12, cy + 4, !s->alive ? "Пробел - заново" : "P - пауза", C_DIM);
        int bx = cx + 8, by = cy + 26;
        rrect(bx, by, 320, 240, 10, 0x1F2A24, 255);
        set_clip(bx, by, bx + 320, by + 240);
        for (int i = s->len - 1; i >= 0; i--) rrect(bx + s->x[i] * 16 + 1, by + s->y[i] * 16 + 1, 14, 14, 5, i == 0 ? 0x7CFFA0 : 0x32C864, 255);
        disc(bx + s->fx * 16 + 8, by + s->fy * 16 + 8, 6, 0xFF453A, 255);
        reset_clip(); set_clip(cx, cy, cx + cw, cy + ch);
        if (s->paused && s->alive) { rrect(bx + 80, by + 92, 160, 56, 12, 0x000000, 150); textb_c(bx + 80, by + 112, 160, "Пауза", 0xFFFFFF); }
        if (!s->alive) { rrect(bx + 80, by + 92, 160, 56, 12, 0x000000, 150); textb_c(bx + 80, by + 112, 160, "Игра окончена", 0xFFFFFF); }
        break; }
    case APP_TTT: {
        TttSt *g = &w->u.g;
        for (int i = 1; i < 3; i++) { rrect(cx + 16 + i * 64 - 1, cy + 34, 3, 180, 1, C_BORDER, 255); rrect(cx + 22, cy + 28 + i * 64 - 1, 180, 3, 1, C_BORDER, 255); }
        for (int i = 0; i < 9; i++) {
            int x = cx + 16 + (i % 3) * 64, y = cy + 28 + (i / 3) * 64;
            if (g->b[i] == 1) { tline(x + 16, y + 16, x + 48, y + 48, 5, C_ACC); tline(x + 48, y + 16, x + 16, y + 48, 5, C_ACC); }
            else if (g->b[i] == 2) { disc(x + 32, y + 32, 18, 0xF04A6E, 255); disc(x + 32, y + 32, 12, C_FACE, 255); }
        }
        const char *st = g->status == 1 ? "Вы победили!" : g->status == 2 ? "Победил компьютер" : g->status == 3 ? "Ничья" : "Ваш ход (X)";
        textb_c(cx, cy + 4, cw, st, C_TEXT);
        char b[16]; text(cx + 8, cy + 224, "Победы:", C_DIM); itoa_(g->w, b); text(cx + 62, cy + 224, b, C_TEXT);
        text(cx + 84, cy + 224, "Ничьи:", C_DIM); itoa_(g->d, b); text(cx + 132, cy + 224, b, C_TEXT);
        text(cx + 152, cy + 224, "Пораж.:", C_DIM); itoa_(g->l, b); text(cx + 206, cy + 224, b, C_TEXT);
        button(cx + cw / 2 - 60, cy + 254, 120, 26, "Новая игра", 0, 1);
        break; }
    case APP_CLOCK: {
        int ox = cx + cw / 2, oy = cy + 116;
        disc(ox, oy, 100, 0x0D0E17, 255); rring(ox - 100, oy - 100, 200, 200, 100, C_BORDER, 255);
        for (int i = 0; i < 60; i += (1)) {
            int s = sin60[i], c = sin60[(i + 15) % 60];
            int r0 = i % 5 ? 92 : 84, r1 = 96;
            line(ox + s * r0 / 1000, oy - c * r0 / 1000, ox + s * r1 / 1000, oy - c * r1 / 1000, i % 5 ? 0x4A4F78 : 0xC8CCE8);
        }
        int hm = (clk_h % 12) * 5 + clk_m / 12;
        tline(ox, oy, ox + sin60[hm % 60] * 50 / 1000, oy - sin60[(hm + 15) % 60] * 50 / 1000, 5, 0xE8EAF8);
        tline(ox, oy, ox + sin60[clk_m % 60] * 76 / 1000, oy - sin60[(clk_m + 15) % 60] * 76 / 1000, 3, 0xE8EAF8);
        line(ox, oy, ox + sin60[clk_s % 60] * 84 / 1000, oy - sin60[(clk_s + 15) % 60] * 84 / 1000, 0xFF3B30);
        disc(ox, oy, 4, 0xFF3B30, 255);
        char t[16]; t[0] = (char)('0' + clk_h / 10); t[1] = (char)('0' + clk_h % 10); t[2] = ':'; t[3] = (char)('0' + clk_m / 10); t[4] = (char)('0' + clk_m % 10); t[5] = ':';
        t[6] = (char)('0' + clk_s / 10); t[7] = (char)('0' + clk_s % 10); t[8] = 0;
        textbig(ox - twbig(t) / 2, cy + 228, t, C_TEXT);
        char d[32]; clock_str(d);
        text_c(cx, cy + 266, cw, d, C_DIM);
        { u32 el = sw_acc + (sw_run ? now_ms - sw_t0 : 0); char sb[16]; u32 cs = el / 100; int mmn = (int)(cs / 600 % 100), ss = (int)(cs / 10 % 60);
          sb[0] = (char)('0' + mmn / 10); sb[1] = (char)('0' + mmn % 10); sb[2] = ':'; sb[3] = (char)('0' + ss / 10); sb[4] = (char)('0' + ss % 10); sb[5] = '.'; sb[6] = (char)('0' + cs % 10); sb[7] = 0;
          text_c(cx, cy + 292, cw, "Секундомер", C_DIM);
          textbig(ox - twbig(sb) / 2, cy + 308, sb, C_TEXT);
          button(cx + cw / 2 - 100, cy + 346, 94, 28, sw_run ? "Стоп" : "Старт", 0, 1); button(cx + cw / 2 + 6, cy + 346, 94, 28, "Сброс", 0, 0); }
        break; }
    case APP_FILES: {
        ListSt *l = &w->u.l; int cnt = fs_count();
        text(cx + 14, cy + 4, "Имя", C_DIM); text_r(cx + cw - 16, cy + 4, "Символов", C_DIM);
        panel(cx + 8, cy + 24, cw - 16, ch - 24 - 48, C_FIELD);
        set_clip(cx + 10, cy + 26, cx + cw - 10, cy + ch - 24 - 48 + 22);
        for (int k = 0; k < cnt; k++) {
            int f = fs_nth(k), ry = cy + 27 + k * 22;
            if (k == l->sel) rrect(cx + 12, ry, cw - 24, 20, 6, C_ACC, 255);
            u32 fg = k == l->sel ? 0xFFFFFF : C_TEXT;
            draw_icon(APP_NOTE, cx + 18, ry + 2, 16);
            text(cx + 42, ry + 2, fs[f].name, fg);
            char b[12]; itoa_(fs[f].len, b); text_r(cx + cw - 22, ry + 2, b, fg);
        }
        set_clip(cx, cy, cx + cw, cy + ch);
        button(cx + 8, cy + ch - 40, 84, 28, "Открыть", 0, 1); button(cx + 98, cy + ch - 40, 84, 28, "Удалить", 0, 0); button(cx + 188, cy + ch - 40, 84, 28, "Новый", 0, 0); button(cx + 278, cy + ch - 40, 84, 28, "Копия", 0, 0);
        break; }
    case APP_PIANO: {
        static const char *const tn[4] = { "Ода радости", "Ёлочка", "Гамма", "Стоп" };
        static const int tx[4] = { 8, 124, 204, 276 }, tww[4] = { 108, 76, 68, 60 };
        for (int i = 0; i < 4; i++) button(cx + tx[i], cy + 8, tww[i], 26, tn[i], i < 3 && pl_tune == i, i == 3);
        static const int WS[14] = { 0, 2, 4, 5, 7, 9, 11, 12, 14, 16, 17, 19, 21, 23 };
        for (int i = 0; i < 14; i++) {
            int x = cx + 10 + i * 30, on = spk_sem == WS[i];
            rrect_g(x, cy + 48, 29, 160, 5, on ? C_ACC : 0xF2F4FF, on ? C_ACC_D : 0xB8BCD6, 255);
        }
        for (int i = 0; i < 13; i++) if (i % 7 == 0 || i % 7 == 1 || i % 7 == 3 || i % 7 == 4 || i % 7 == 5) {
            int x = cx + 10 + i * 30 + 21, on = spk_sem == WS[i] + 1;
            rrect_g(x, cy + 48, 18, 96, 3, on ? C_ACC : 0x2A2D44, on ? C_ACC_D : 0x0A0B12, 255); rring(x, cy + 48, 18, 96, 3, C_BORDER, 255);
        }
        text_c(cx, cy + 218, cw, "Клавиши (латиница): A S D F G H J K L ; - белые, W E T Y U O P - чёрные", C_DIM);
        text_c(cx, cy + 238, cw, "Звук идёт через PC-динамик; в некоторых эмуляторах он может молчать", C_DIM);
        break; }
    case APP_2048: {
        G48 *g = &w->u.g48; char b[16];
        text(cx + 14, cy + 10, "Счёт", C_DIM); itoa_(g->score, b); textb(cx + 14, cy + 28, b, C_TEXT);
        button(cx + cw - 124, cy + 14, 110, 30, "Новая игра", 0, 1);
        static const u32 TC[12] = { 0x3A4170, 0x4C5599, 0x2F7BFF, 0x23A6D5, 0x1FB56A, 0x8BC34A, 0xE8B80A, 0xE8780A, 0xE5483C, 0xE0359A, 0x9B59E8, 0xFFFFFF };
        rrect(cx + 8, cy + 60, 328, 328, 12, C_FIELD, 255); rring(cx + 8, cy + 60, 328, 328, 12, C_BORDER, 255);
        for (int i = 0; i < 16; i++) {
            int x = cx + 16 + (i % 4) * 80, y = cy + 68 + (i / 4) * 80, v = g->b[i], k = 0;
            if (!v) { rrect(x, y, 72, 72, 9, C_BTN_D, 255); continue; }
            for (int t = v; t > 1; t >>= 1) k++;
            int ci = k > 12 ? 11 : k - 1; if (ci < 0) ci = 0;
            rrect_g(x, y, 72, 72, 9, mix(TC[ci], 0xFFFFFF, 25), TC[ci], 255);
            itoa_(v, b); text_f(&F_BOLD, x + (72 - twb(b)) / 2, y + 28, b, k >= 12 ? 0x111118 : 0xFFFFFF);
        }
        if (g->over) { rrect(cx + 8, cy + 60, 328, 328, 12, 0x000000, 150); textb_c(cx + 8, cy + 214, 328, "Игра окончена", 0xFFFFFF); }
        text_c(cx, cy + 398, cw, "Стрелки или WASD", C_DIM);
        break; }
    case APP_CRAFT: {
        CraftSt *c = &w->u.cr; char b[24];
        int VW = 480, VH = 288, vx0 = cx, vy0 = cy + 22;
        itoa_(c->mined, b); text(cx + 10, cy + 3, "Добыто:", C_DIM); textb(cx + 70, cy + 3, b, C_TEXT);
        text_r(cx + cw - 10, cy + 3, "WASD ходьба, Q/E поворот, ЛКМ ломать, ПКМ ставить", C_DIM);
        set_clip(vx0, vy0, vx0 + VW, vy0 + VH);
        craft_view(c, vx0, vy0);
        { int tt = (int)((now_ms / 1000) % 160), dn = tt < 80 ? tt : 160 - tt, night = dn * 130 / 80; if (night) recta(vx0, vy0, VW, VH, 0x050818, night); }
        { int cxm = vx0 + VW / 2, cym = vy0 + VH / 2; recta(cxm - 8, cym - 1, 16, 2, 0xFFFFFF, 200); recta(cxm - 1, cym - 8, 2, 16, 0xFFFFFF, 200);
          int d[3], h[8]; cr_basis(c); cr_dir(CRW_R / 2, CRH_R / 2, d);
          if (cr_ray(c, c->px, c->py, c->pz + 400, d, 5 * 4096, h)) { glass(vx0 + VW - 110, vy0 + VH - 28, 100, 22, 11, 0x14151E, 170, 3); text_c(vx0 + VW - 110, vy0 + VH - 24, 100, BN[h[6]], 0xFFFFFF); } }
        set_clip(cx, cy, cx + cw, cy + ch);
        for (int i = 1; i <= 7; i++) {
            int x = cx + 8 + (i - 1) * 52, y = cy + 314;
            rrect(x, y, 48, 40, 8, i == c->sel ? C_ACC : C_BTN, i == c->sel ? 120 : 255);
            rring(x, y, 48, 40, 8, i == c->sel ? C_ACC : C_BORDER, 255);
            rect(x + 16, y + 4, 16, 16, BC[i]); if (i == 4) recta(x + 20, y + 4, 2, 16, 0, 55);
            itoa_(c->inv[i], b); text_c(x, y + 22, 48, b, C_TEXT);
        }
        button(cx + 376, cy + 314, 96, 40, "Крафт (C)", 0, 0);
        break; }
    case APP_AI: ai_draw(cx, cy, cw, ch); break;
    case APP_MAZE: {
        MazeSt *m = &w->u.mz; char b[16]; int vx = cx + 10, vy = cy + 34;
        text(cx + 14, cy + 8, "Кристаллы:", C_DIM); itoa_(m->gems, b); { int k = (int)(b[1] ? 2 : 1); b[k] = '/'; itoa_(m->total, b + k + 1); }
        textb(cx + 94, cy + 8, b, C_TEXT);
        { u32 sec = ((m->won ? m->tend : now_ms) - m->t0) / 1000; char t[8]; t[0] = (char)('0' + sec / 60 % 10); t[1] = ':'; t[2] = (char)('0' + sec % 60 / 10); t[3] = (char)('0' + sec % 10); t[4] = 0; text_r(cx + cw - 14, cy + 8, t, C_TEXT); }
        text_c(cx, cy + 8, cw, m->open ? "Выход открыт (золотая дверь)!" : "Соберите все кристаллы", m->open ? 0xE0A020 : C_DIM);
        set_clip(vx, vy, vx + MVW, vy + MVH);
        maze_draw(m, vx, vy);
        for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) {
            char ch_ = MMAP[y][x]; if (ch_ == '#') recta(vx + MVW - 68 + x * 4, vy + 4 + y * 4, 4, 4, 0xFFFFFF, 150);
            else if (ch_ == 'E') recta(vx + MVW - 68 + x * 4, vy + 4 + y * 4, 4, 4, 0xFFC15A, 230);
        }
        for (int i = 0; i < m->total; i++) if (m->ga[i]) rect(vx + MVW - 68 + m->gx[i] / 256 - 1, vy + 4 + m->gy[i] / 256 - 1, 2, 2, 0x35E0FF);
        { int ppx = vx + MVW - 68 + m->px / 256, ppy = vy + 4 + m->py / 256; rect(ppx - 1, ppy - 1, 3, 3, 0xFF3B3B); line(ppx, ppy, ppx + cos_d(m->ang) * 5 / 256, ppy + sin_d(m->ang) * 5 / 256, 0xFF3B3B); }
        if (m->won) { rrect(vx + 60, vy + 90, 280, 70, 12, 0x000000, 190); textb_c(vx + 60, vy + 100, 280, "Вы выбрались!", 0xFFFFFF); text_c(vx + 60, vy + 128, 280, "N - сыграть ещё раз", 0xD6DAF0); }
        set_clip(cx, cy, cx + cw, cy + ch);
        text_c(cx, cy + 290, cw, "W S вперёд/назад   A D поворот   Q E шаг вбок   N заново", C_DIM);
        break; }
    case APP_MEM: {
        MemSt *m = &w->u.mem; char b[16];
        text(cx + 14, cy + 10, "Ходы", C_DIM); itoa_(m->moves, b); textb(cx + 14, cy + 28, b, C_TEXT);
        button(cx + cw - 124, cy + 14, 110, 30, "Новая игра", 0, 1);
        static const u32 MC8[8] = { 0x2F7BFF, 0xE0359A, 0x1FB56A, 0xE8780A, 0x9B59E8, 0xE5483C, 0x23A6D5, 0xE8B80A };
        for (int i = 0; i < 16; i++) {
            int x = cx + 8 + (i % 4) * 82, y = cy + 60 + (i / 4) * 82;
            if (m->st[i]) {
                rrect_g(x, y, 76, 76, 10, mix(MC8[m->c[i]], 0xFFFFFF, 30), MC8[m->c[i]], m->st[i] == 2 ? 150 : 255);
                char l[2] = { (char)('A' + m->c[i]), 0 }; textb_c(x, y + 29, 76, l, 0xFFFFFF);
            } else { rrect(x, y, 76, 76, 10, C_BTN, 255); rring(x, y, 76, 76, 10, C_ACC, 120); text_c(x, y + 30, 76, "?", C_DIM); }
        }
        if (m->done == 8) { rrect(cx + 8, cy + 150, 328, 70, 12, 0x000000, 190); textb_c(cx + 8, cy + 176, 328, "Победа!", 0xFFFFFF); }
        break; }
    case APP_TETRIS: tt_draw(&w->u.gm, cx, cy, cw, ch); break;
    case APP_BREAK: bk_draw(&w->u.gm, cx, cy, cw, ch); break;
    case APP_FLAP: fl_draw(&w->u.gm, cx, cy, cw, ch); break;
    case APP_TIMER: tm_draw(&w->u.gm, cx, cy, cw, ch); break;
    case APP_MON: mon_draw(cx, cy, cw, ch); break;
    case APP_PONG: {
        PongSt *g = &w->u.pg; char b[16]; int fx = cx + 10, fy = cy + 40;
        itoa_(g->sc, b); textb(cx + 14, cy + 10, "Вы", C_DIM); textb(cx + 50, cy + 10, b, C_TEXT);
        itoa_(g->sa, b); textb(cx + cw - 14 - twb(b), cy + 10, b, C_TEXT); text_r(cx + cw - 36, cy + 10, "Комп.", C_DIM);
        text_c(cx, cy + 10, cw, g->over ? (g->sc > g->sa ? "Вы победили! Пробел - заново" : "Проигрыш. Пробел - заново") : "Мышь или W S - ракетка", C_DIM);
        rrect(fx, fy, PGW, PGH, 8, 0x0D0E17, 255); rring(fx, fy, PGW, PGH, 8, C_BORDER, 255);
        for (int y = 8; y < PGH - 8; y += 16) rect(fx + PGW / 2 - 1, fy + y, 2, 8, C_BORDER);
        rrect(fx + 8, fy + g->py, 8, 50, 3, C_ACC, 255); rrect(fx + PGW - 16, fy + g->ay, 8, 50, 3, 0xE0359A, 255);
        disc(fx + g->bx, fy + g->by, 5, 0xFFFFFF, 255);
        break; }
    case APP_WEB: {
        WebSt *ws = &w->u.web; int idx = (int)(w - wins);
        button(cx + 8, cy + 6, 30, 26, "<", 0, 0); button(cx + 44, cy + 6, 60, 26, "Домой", 0, 0);
        button(cx + cw - 72, cy + 6, 30, 26, "^", 0, 0); button(cx + cw - 38, cy + 6, 30, 26, "v", 0, 0);
        rrect(cx + 110, cy + 6, cw - 194, 26, 13, C_FIELD, 255); rring(cx + 110, cy + 6, cw - 194, 26, 13, C_BORDER, 255);
        { char ab[48]; const char *nm = ws->fid >= 0 ? fs[ws->fid].name : WEB_NAME[ws->page < 0 || ws->page > 8 ? 0 : ws->page];
          int k = 0; const char *pf = "lastep://"; while (*pf) ab[k++] = *pf++; while (*nm && k < 46) ab[k++] = *nm++; ab[k] = 0;
          text(cx + 124, cy + 11, ab, C_DIM); }
        panel(cx + 8, cy + 40, cw - 16, ch - 48, C_FIELD);
        set_clip(cx + 10, cy + 42, cx + cw - 10, cy + ch - 10);
        ws->content_h = web_render(idx, web_source(ws), cx + 22, cy + 48, cw - 56, ch - 56, ws->scroll);
        set_clip(cx, cy, cx + cw, cy + ch);
        { int th = ch - 60, view = ch - 56, tot = ws->content_h > view ? ws->content_h : view;
          int bh = th * view / tot; if (bh < 20) bh = 20;
          int bp = tot > view ? (th - bh) * ws->scroll / (tot - view) : 0;
          rrect(cx + cw - 18, cy + 46, 6, th, 3, C_BTN_D, 255); rrect(cx + cw - 18, cy + 46 + bp, 6, bh, 3, C_ACC, 255); }
        break; }
    case APP_CAL: {
        static const char *const MN[12] = { "Январь", "Февраль", "Март", "Апрель", "Май", "Июнь", "Июль", "Август", "Сентябрь", "Октябрь", "Ноябрь", "Декабрь" };
        int m = clk_mo - 1 + w->u.l.sel, y = clk_y + (m >= 0 ? m / 12 : -((11 - m) / 12)); m = ((m % 12) + 12) % 12;
        char b[32]; int k = 0; const char *p = MN[m]; while (*p) b[k++] = *p++; b[k++] = ' '; k += itoa_(y, b + k);
        button(cx + 12, cy + 8, 30, 26, "<", 0, 0); button(cx + cw - 42, cy + 8, 30, 26, ">", 0, 0);
        textb_c(cx, cy + 13, cw, b, C_TEXT);
        static const char *const dn[7] = { "Пн", "Вт", "Ср", "Чт", "Пт", "Сб", "Вс" };
        for (int i = 0; i < 7; i++) text_c(cx + 10 + i * 37, cy + 46, 37, dn[i], i > 4 ? 0xE5342B : C_DIM);
        static const int dm[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
        int nd = dm[m] + (m == 1 && ((y % 4 == 0 && y % 100) || y % 400 == 0)), c0 = (weekday(1, m + 1, y) + 6) % 7;
        for (int d = 1; d <= nd; d++) {
            int idx = c0 + d - 1, x = cx + 10 + (idx % 7) * 37, yy = cy + 70 + (idx / 7) * 34; char n[4]; itoa_(d, n);
            int today = w->u.l.sel == 0 && d == clk_d;
            if (today) disc(x + 18, yy + 13, 14, C_ACC, 255);
            text_c(x, yy + 5, 37, n, today ? 0xFFFFFF : (idx % 7 > 4 ? 0xE5342B : C_TEXT));
        }
        button(cx + cw / 2 - 45, cy + ch - 40, 90, 28, "Сегодня", 0, 1);
        break; }
    case APP_SET: {
        textb(cx + 16, cy + 12, "Обои", C_TEXT);
        static const u32 sw_[4] = { 0x8A4BFF, 0xFF6A5A, 0x1EC8A0, 0x6A7A9A };
        for (int i = 0; i < 4; i++) { rrect(cx + 16 + i * 70, cy + 38, 62, 44, 10, sw_[i], 255); rring(cx + 16 + i * 70, cy + 38, 62, 44, 10, i == wall_theme ? C_ACC : C_BORDER, 255); if (i == wall_theme) rring(cx + 15 + i * 70, cy + 37, 64, 46, 11, C_ACC, 255); }
        textb(cx + 16, cy + 104, "Раскладка клавиатуры", C_TEXT);
        button(cx + 16, cy + 130, 90, 28, "English", !lang, 0); button(cx + 112, cy + 130, 90, 28, "Русский", lang, 0);
        textb(cx + 16, cy + 176, "Цвет акцента", C_TEXT);
        { static const u32 ac[4] = { 0xB48CFF, 0x4CE0FF, 0xFFC21A, 0xFF5CE0 };
          for (int i = 0; i < 4; i++) { disc(cx + 32 + i * 44, cy + 216, 15, ac[i], 255); if (i == accent_idx) rring(cx + 14 + i * 44, cy + 198, 36, 36, 18, 0xFFFFFF, 255); } }
        textb(cx + 16, cy + 246, "Звуки системы", C_TEXT);
        button(cx + 16, cy + 270, 90, 28, "Вкл", snd_on, 0); button(cx + 112, cy + 270, 90, 28, "Выкл", !snd_on, 0);
        textb(cx + 16, cy + 312, "Оформление", C_TEXT);
        button(cx + 16, cy + 336, 90, 28, "Светлое", ui_light, 0); button(cx + 112, cy + 336, 90, 28, "Тёмное", !ui_light, 0);
        textb(cx + 16, cy + 376, "Язык системы", C_TEXT);
        for (int i = 0; i < 5; i++) button(cx + 12 + i * 60, cy + 400, 58, 26, LANG_NAME[i], ui_lang == i, 0);
        text(cx + 16, cy + 436, "LastepOS 1.0, экран 800x600", C_DIM);
        break; }
    case APP_TASKS: {
        ListSt *l = &w->u.l;
        char b[48]; u32 s = now_ms / 1000;
        b[0] = (char)('0' + s / 36000 % 10); b[1] = (char)('0' + s / 3600 % 10); b[2] = ':';
        b[3] = (char)('0' + s / 600 % 6); b[4] = (char)('0' + s / 60 % 10); b[5] = ':';
        b[6] = (char)('0' + s / 10 % 6); b[7] = (char)('0' + s % 10); b[8] = 0;
        text(cx + 14, cy + 8, "Время работы:", C_DIM); text(cx + 130, cy + 8, b, C_TEXT);
        char cpu[16]; plat_cpu(cpu);
        text(cx + 14, cy + 26, "Процессор:", C_DIM); text(cx + 130, cy + 26, cpu, C_TEXT);
        int mb = plat_ram_mb(); text(cx + 14, cy + 44, "Память:", C_DIM);
        if (mb > 0) { int k = itoa_(mb, b); b[k++] = ' '; b[k++] = 'M'; b[k++] = 'B'; b[k] = 0; text(cx + 130, cy + 44, b, C_TEXT); }
        else text(cx + 130, cy + 44, "неизвестно", C_TEXT);
        text(cx + 14, cy + 62, "Экран:", C_DIM); text(cx + 130, cy + 62, "800x600", C_TEXT);
        int idx[MAXW], n = task_list(idx);
        textb(cx + 14, cy + 86, "Запущенные окна", C_TEXT);
        int ly = cy + 104, lh = ch - 104 - 48;
        panel(cx + 8, ly, cw - 16, lh, C_FIELD);
        set_clip(cx + 10, ly + 2, cx + cw - 10, ly + lh - 2);
        for (int k = 0; k < n; k++) {
            int ry = ly + 3 + k * 22;
            if (k == l->sel) rrect(cx + 12, ry, cw - 24, 20, 6, C_ACC, 255);
            text(cx + 20, ry + 2, wins[idx[k]].title, k == l->sel ? 0xFFFFFF : C_TEXT);
        }
        set_clip(cx, cy, cx + cw, cy + ch);
        button(cx + cw / 2 - 146, cy + ch - 40, 140, 28, "Показать", 0, 0); button(cx + cw / 2 + 6, cy + ch - 40, 140, 28, "Завершить", 0, 1);
        break; }
    }
    reset_clip();
}

void gui_render(void) {
    fps_cnt++;
    reset_clip();
    if (exit_req || exit_pend) {
        for (int i = 0; i < SW * SH; i++) gfx[i] = 0;
        const char *m = (exit_req ? exit_req : exit_pend) == 1 ? "Теперь питание компьютера можно отключить." : "Перезагрузка...";
        logo(SW / 2 - 48, SH / 2 - 130 + (sin60[(now_ms / 50) % 60] > 0 ? 0 : 3), 96);
        text_c(0, SH / 2 - 8, SW, m, 0xFFFFFF);
        dirty = 0; return;
    }
    if (login) { draw_login(); draw_final(); draw_cursor(); dirty = 0; return; }
    for (int i = 0; i < SW * SH; i++) gfx[i] = wall[i];
    int active = top_active();
    nwl = 0;
    draw_widgets();
    for (int k = 0; k < nz; k++) if (!wins[zo[k]].min) {
        Win *ww = &wins[zo[k]]; int el = (int)(now_ms - ww->t0), off = 0;
        if (el >= 0 && el < 260) { int q = 256 - el * 256 / 260; off = (q * q >> 8) * 26 / 256; }
        ww->y += off; draw_window(zo[k], zo[k] == active); ww->y -= off;
    }
    pet_update();
    draw_pet_overlay();
    draw_menubar();
    draw_dock();
    draw_statusbar();
    draw_startmenu();
    draw_dropdown();
    { int el = (int)(now_ms - fade_t0); if (el >= 0 && el < 600) recta(0, 0, SW, SH, 0x000000, 255 - el * 255 / 600); }
    draw_final();
    draw_cursor();
    dirty = 0;
}

/* ================= ввод: мышь ================= */
static void login_ok(void) {
    fade_t0 = now_ms; cur_user = sel_user; login = 0; sel_user = -1; pw_len = 0; pw_err = 0; pw_in[0] = 0;
    if (!welcomed) {
        welcomed = 1;
        int i = open_app(APP_ABOUT);
        if (i >= 0) { wins[i].x = (SW - wins[i].w) / 2 + 40; wins[i].y = 120; wins[i].rx = wins[i].x; wins[i].ry = wins[i].y; }
    }
    snd_play(1); dirty = 1;
}
static void login_try(void) {
    if (sel_user < 0) return;
    pw_in[pw_len] = 0;
    if (users[sel_user].hash == pw_hash(pw_in)) login_ok();
    else { pw_err = 1; pw_len = 0; warn("Неверный пароль"); }
}
static void login_click(void) {
    int n = 0, idx[NUSERS];
    for (int i = 0; i < NUSERS; i++) if (users[i].used) idx[n++] = i;
    for (int k = 0; k < n; k++) if (in(mx, my, login_x(k, n), 166, 130, 134)) {
        sel_user = idx[k]; pw_len = 0; pw_err = 0; snd_play(0);
        if (!users[sel_user].hash) login_ok();
        return;
    }
    if (sel_user >= 0 && users[sel_user].hash && in(mx, my, SW / 2 - 45, 372, 90, 32)) { login_try(); return; }
    if (in(mx, my, SW / 2 - 130, SH - 64, 114, 32)) request_exit(2);
    else if (in(mx, my, SW / 2 + 16, SH - 64, 104, 32)) request_exit(1);
}
static void login_char(u16 c) {
    if (sel_user < 0 || !users[sel_user].hash) return;
    if (c == 27) { sel_user = -1; pw_len = 0; }
    else if (c == '\n') login_try();
    else if (c == '\b') { if (pw_len) pw_len--; pw_err = 0; }
    else if (c >= 32 && c < 127 && pw_len < 23) { pw_in[pw_len++] = (char)c; pw_err = 0; }
}
static void do_logout(void) {
    for (int i = 0; i < MAXW; i++) wins[i].used = 0;
    nz = 0; menu_open = 0; sqlen = 0; dd = 0; drag_win = -1; stroke = 0;
    login = 1; cur_user = -1; sel_user = -1; pw_len = 0; pw_err = 0; snd_play(2); dirty = 1;
}
static void do_action(int a) {
    int act = top_active();
    switch (a) {
    case 0: open_app(APP_ABOUT); break;
    case 1: open_app(APP_TASKS); break;
    case 2: open_app(APP_SET); break;
    case 3: open_app(APP_TERM); break;
    case 4: open_app(APP_FILES); break;
    case 5: do_logout(); return;
    case 6: request_exit(2); break;
    case 7: request_exit(1); break;
    case 10: if (act >= 0) wins[act].min = 1; break;
    case 11: if (act >= 0) toggle_max(&wins[act]); break;
    case 12: if (act >= 0) close_win(act); break;
    case 13: for (int i = 0; i < MAXW; i++) if (wins[i].used) wins[i].min = 1; break;
    case 14: if (nz > 1) { int b = zo[0]; if (wins[b].min) wins[b].min = 0; front(b); } break;
    case 15: for (int i = 0; i < MAXW; i++) if (wins[i].used) close_win(i); break;
    }
    dirty = 1;
}

static void app_click(Win *w, int lx, int ly, int idx) {
    int cx, cy, cw, ch; client_rect(w, &cx, &cy, &cw, &ch);
    (void)cx; (void)cy;
    switch (w->type) {
    case APP_CALC:
        for (int i = 0; i < CALC_NB; i++) {
            int bx, by, bw, bh; calc_rect(i, &bx, &by, &bw, &bh);
            if (in(lx, ly, bx, by, bw, bh)) { calc_press(&w->u.c, calc_btn[i].code); return; }
        }
        break;
    case APP_NOTE:
        if (in(lx, ly, 8, 6, 100, 26)) note_save(w);
        else if (in(lx, ly, 116, 6, 80, 26)) { NoteSt *n = &w->u.n; n->len = n->pos = 0; n->fid = -1; set_title(w, "Блокнот", 0); }
        break;
    case APP_ABOUT: if (in(lx, ly, cw / 2 - 40, ch - 44, 80, 28)) close_win(idx); break;
    case APP_CLOCK:
        if (in(lx, ly, cw / 2 - 100, 346, 94, 28)) { if (sw_run) { sw_acc += now_ms - sw_t0; sw_run = 0; } else { sw_t0 = now_ms; sw_run = 1; } }
        else if (in(lx, ly, cw / 2 + 6, 346, 94, 28)) { sw_acc = 0; sw_t0 = now_ms; }
        break;
    case APP_PAINT:
        for (int i = 0; i < 7; i++) if (in(lx, ly, 8 + i * 62, 6, 60, 22)) { p_tool = i; return; }
        for (int i = 0; i < 3; i++) if (in(lx, ly, 8 + i * 28, 54, 26, 22)) { p_size = i == 0 ? 1 : i == 1 ? 3 : 6; return; }
        if (in(lx, ly, 98, 54, 90, 22)) { for (int i = 0; i < PW * PH; i++) { u8 t = cv[i]; cv[i] = cvu[i]; cvu[i] = t; } return; }
        if (in(lx, ly, 194, 54, 90, 22)) { for (int i = 0; i < PW * PH; i++) { cvu[i] = cv[i]; cv[i] = 15; } return; }
        for (int i = 0; i < 16; i++) if (in(lx, ly, 8 + i * 24, 32, 22, 16)) { p_col = i; return; }
        if (in(lx, ly, 8, 80, PW, PH)) {
            int x = lx - 8, y = ly - 80;
            if (p_tool == 6) { p_col = cv[y * PW + x] & 15; p_tool = 0; return; }
            for (int i = 0; i < PW * PH; i++) cvu[i] = cv[i];
            if (p_tool == 2) paint_fill(x, y, (u8)p_col);
            else if (p_tool >= 3) { stroke = 2; sh_x = x; sh_y = y; }
            else { stroke = 1; pl_x = x; pl_y = y; paint_stroke_to(x, y); }
        }
        break;
    case APP_MINES: {
        MineSt *m = &w->u.m;
        if (in(lx, ly, cw / 2 - 14, 8, 28, 26)) { mines_new(m); return; }
        if (m->state) return;
        for (int i = 0; i < 81; i++) {
            if (!in(lx, ly, 8 + (i % 9) * MC, MY0 + (i / 9) * MC, MC, MC)) continue;
            if (m->st[i] == 2) return;
            if (!m->placed) mines_place(m, i);
            mines_reveal(m, i);
            if (m->state == 2) { m->t_end = now_ms; return; }
            mines_check(m);
            return;
        }
        break; }
    case APP_TTT: {
        TttSt *g = &w->u.g;
        if (in(lx, ly, cw / 2 - 60, 254, 120, 26)) { ttt_new(g); return; }
        if (g->over) return;
        for (int i = 0; i < 9; i++) if (in(lx, ly, 16 + (i % 3) * 64, 28 + (i / 3) * 64, 64, 64) && !g->b[i]) {
            g->b[i] = 1; ttt_finish(g);
            if (!g->over) { ttt_ai(g); ttt_finish(g); }
            return;
        }
        break; }
    case APP_FILES: {
        ListSt *l = &w->u.l;
        int cnt = fs_count();
        if (in(lx, ly, 8, 24, cw - 16, ch - 24 - 48)) {
            int row = (ly - 27) / 22;
            if (row >= 0 && row < cnt) {
                if (l->last_row == row && now_ms - l->last_ms < 600) { int f = fs_nth(row); if (f >= 0) open_note_file(f); l->last_row = -1; }
                else { l->sel = row; l->last_row = row; l->last_ms = now_ms; }
            } else l->sel = -1;
        } else if (in(lx, ly, 8, ch - 40, 84, 28)) { int f = fs_nth(l->sel); if (f >= 0) open_note_file(f); }
        else if (in(lx, ly, 98, ch - 40, 84, 28)) { int f = fs_nth(l->sel); if (f >= 0) { fs[f].used = 0; l->sel = -1; } }
        else if (in(lx, ly, 278, ch - 40, 84, 28)) {
            int f = fs_nth(l->sel);
            if (f >= 0) {
                char nm[24]; const char *pre = "copy_"; int k = 0; while (*pre) nm[k++] = *pre++;
                for (int i = 0; fs[f].name[i] && k < 23; i++) nm[k++] = fs[f].name[i];
                nm[k] = 0;
                int d = fs_find(nm) >= 0 ? -1 : fs_create(nm);
                if (d >= 0) { for (int i = 0; i < fs[f].len; i++) fs[d].text[i] = fs[f].text[i]; fs[d].len = fs[f].len; }
            }
        }
        else if (in(lx, ly, 188, ch - 40, 84, 28)) {
            char nm[24]; fs_new_name(nm);
            int f = fs_create(nm);
            if (f >= 0) open_note_file(f);
        }
        break; }
    case APP_WEB: {
        WebSt *ws = &w->u.web;
        if (in(lx, ly, 8, 6, 30, 26)) web_back(ws);
        else if (in(lx, ly, 44, 6, 60, 26)) { ws->fid = -1; ws->page = 0; ws->scroll = 0; ws->hn = 0; }
        else if (in(lx, ly, cw - 72, 6, 30, 26)) web_scroll(w, -60, ch);
        else if (in(lx, ly, cw - 38, 6, 30, 26)) web_scroll(w, 60, ch);
        else for (int i = 0; i < nwl; i++) if (wlinks[i].w == idx && in(mx, my, wlinks[i].x, wlinks[i].y, wlinks[i].wd, wlinks[i].ht)) { char h[24]; str_cpy(h, wlinks[i].href, 24); web_go(w, h); break; }
        break; }
    case APP_PIANO: {
        static const int tx[4] = { 8, 124, 204, 276 }, tww[4] = { 108, 76, 68, 60 };
        static const int WS[14] = { 0, 2, 4, 5, 7, 9, 11, 12, 14, 16, 17, 19, 21, 23 };
        for (int i = 0; i < 4; i++) if (in(lx, ly, tx[i], 8, tww[i], 26)) {
            if (i == 3) { pl_tune = -1; plat_beep(0); spk_sem = -1; } else { pl_tune = i; pl_pos = 0; pl_next = now_ms; pet_ev(256, 6000); }
            return;
        }
        for (int i = 0; i < 13; i++) if ((i % 7 == 0 || i % 7 == 1 || i % 7 == 3 || i % 7 == 4 || i % 7 == 5) && in(lx, ly, 10 + i * 30 + 21, 48, 18, 96)) { pet_ev(256, 3500); spk_note(WS[i] + 1, 300); return; }
        for (int i = 0; i < 14; i++) if (in(lx, ly, 10 + i * 30, 48, 29, 160)) { pet_ev(256, 3500); spk_note(WS[i], 300); return; }
        break; }
    case APP_AI: ai_click(lx, ly); break;
    case APP_CRAFT: {
        CraftSt *c = &w->u.cr;
        if (ly >= 314) {
            for (int i = 1; i <= 7; i++) if (in(lx, ly, 8 + (i - 1) * 52, 314, 48, 40)) c->sel = i;
            if (in(lx, ly, 376, 314, 96, 40)) craft_craft(c);
        } else if (ly >= 22 && ly < 310) craft_hit(c, lx / 4, (ly - 22) / 4, 0);
        break; }
    case APP_MEM:
        if (in(lx, ly, cw - 124, 14, 110, 30)) mem_new(&w->u.mem);
        else for (int i = 0; i < 16; i++) if (in(lx, ly, 8 + (i % 4) * 82, 60 + (i / 4) * 82, 76, 76)) mem_click(&w->u.mem, i);
        break;
    case APP_TETRIS: if (w->u.gm.over) tt_new(&w->u.gm); break;
    case APP_BREAK: bk_launch(&w->u.gm); break;
    case APP_FLAP: fl_flap(&w->u.gm); break;
    case APP_TIMER: tm_click(&w->u.gm, lx, ly, cw); break;
    case APP_PONG: if (w->u.pg.over) pong_new(&w->u.pg); break;
    case APP_2048:
        if (in(lx, ly, cw - 124, 14, 110, 30)) g48_new(&w->u.g48);
        break;
    case APP_CAL:
        if (in(lx, ly, 12, 8, 30, 26)) w->u.l.sel--; else if (in(lx, ly, cw - 42, 8, 30, 26)) w->u.l.sel++;
        else if (in(lx, ly, cw / 2 - 45, ch - 40, 90, 28)) w->u.l.sel = 0;
        break;
    case APP_SET:
        for (int i = 0; i < 4; i++) if (in(lx, ly, 16 + i * 70, 38, 62, 44) && wall_theme != i) { wall_theme = i; make_wall(); }
        for (int i = 0; i < 4; i++) if (in(lx, ly, 14 + i * 44, 198, 36, 36)) set_accent(i);
        if (in(lx, ly, 16, 270, 90, 28)) { snd_on = 1; snd_play(1); } else if (in(lx, ly, 112, 270, 90, 28)) snd_on = 0;
        if (in(lx, ly, 16, 336, 90, 28)) set_theme(1); else if (in(lx, ly, 112, 336, 90, 28)) set_theme(0);
        if (in(lx, ly, 16, 130, 90, 28)) lang = 0; else if (in(lx, ly, 112, 130, 90, 28)) lang = 1;
        for (int i = 0; i < 5; i++) if (in(lx, ly, 12 + i * 60, 400, 58, 26)) { ui_lang = i; dirty = 1; }
        break;
    case APP_TASKS: {
        ListSt *l = &w->u.l;
        int idxs[MAXW], n = task_list(idxs);
        if (in(lx, ly, 8, 104, cw - 16, ch - 104 - 48)) {
            int row = (ly - 107) / 22; l->sel = row >= 0 && row < n ? row : -1;
        } else if (in(lx, ly, cw / 2 - 146, ch - 40, 140, 28)) {
            if (l->sel >= 0 && l->sel < n) { wins[idxs[l->sel]].min = 0; front(idxs[l->sel]); }
        } else if (in(lx, ly, cw / 2 + 6, ch - 40, 140, 28)) {
            if (l->sel >= 0 && l->sel < n) { close_win(idxs[l->sel]); l->sel = -1; }
        }
        break; }
    }
}

static void dock_click(int k) {
    if (k == 100) { if (menu_open) sm_close(); else sm_open(); return; }
    int t = PIN[k], found = -1;
    for (int j = nz - 1; j >= 0; j--) if (wins[zo[j]].type == t) { found = zo[j]; break; }
    if (found < 0) { open_app(t); return; }
    Win *w = &wins[found];
    if (w->min) { w->min = 0; front(found); }
    else if (found == top_active()) w->min = 1;
    else front(found);
}

static void on_down(void) {
    if (login) { login_click(); return; }
    if ((cc_open || nc_open || sp_open) && panels_click()) return;
    if (!menu_open && !dd && pet_click()) return;
    snd_play(0);
    int dk = dock_at(mx, my);
    if (dd) {
        int k = dd_at(mx, my); int which = dd; dd = 0;
        if (k >= 0) { do_action(which == 1 ? k : 10 + k); return; }
    }
    if (menu_open) {
        int list[APP_COUNT], n = sm_list(list), X = SM_X, Y = SM_Y, by = Y + SM_H - 62;
        int k = sm_at(mx, my, list, n);
        if (k >= 0) { sm_close(); open_app(list[k]); return; }
        if (in(mx, my, X + SM_W - 244, by + 12, 114, 32)) { request_exit(2); return; }
        if (in(mx, my, X + SM_W - 124, by + 12, 104, 32)) { request_exit(1); return; }
        if (in(mx, my, X, Y, SM_W, SM_H)) return;
        sm_close();
        if (dk == 100) return;
    }
    if (my < MBAR_H) {
        char cs[32]; clock_str(cs);
        int lx = SW - 12 - tw(cs) - 40;
        { int ck, cc, sp; mb_geo(&ck, &cc, &sp);
          if (mx >= ck) { open_panel(2); return; }
          if (in(mx, my, cc, 0, 30, MBAR_H)) { open_panel(1); return; }
          if (in(mx, my, sp, 0, 30, MBAR_H)) { open_panel(3); return; } }
        if (mx < 36) dd = 1;
        else if (in(mx, my, mb_win_x() - 8, 0, tw("Окно") + 16, MBAR_H)) dd = 2;
        else if (in(mx, my, lx, 0, 30, MBAR_H)) lang ^= 1;
        return;
    }
    if (status_click()) return;
    if (dk >= 0) { dock_click(dk); return; }
    for (int k = nz - 1; k >= 0; k--) {
        int i = zo[k]; Win *w = &wins[i];
        if (w->min || !in(mx, my, w->x, w->y, w->w, w->h)) continue;
        front(i);
        int b = tl_hit(w, mx, my);
        if (b >= 0) { if (b == 0) close_win(i); else if (b == 1) w->min = 1; else toggle_max(w); return; }
        if (my < w->y + BORDER + TITLE_H) {
            if (!w->max) { drag_win = i; drag_dx = mx - w->x; drag_dy = my - w->y; }
            return;
        }
        int cx, cy, cw, ch; client_rect(w, &cx, &cy, &cw, &ch);
        if (in(mx, my, cx, cy, cw, ch)) app_click(w, mx - cx, my - cy, i);
        return;
    }
    desk_click();
}

static void on_rdown(void) {
    if (menu_open) { sm_close(); return; }
    dd = 0;
    for (int k = nz - 1; k >= 0; k--) {
        Win *w = &wins[zo[k]];
        if (w->min || !in(mx, my, w->x, w->y, w->w, w->h)) continue;
        front(zo[k]);
        int cx, cy, cw, ch; client_rect(w, &cx, &cy, &cw, &ch);
        if (w->type == APP_CRAFT) {
            CraftSt *c = &w->u.cr; int lx = mx - cx, ly = my - cy;
            if (ly >= 22 && ly < 310) craft_hit(c, lx / 4, (ly - 22) / 4, 1);
        }
        if (w->type == APP_MINES && !w->u.m.state) {
            MineSt *m = &w->u.m;
            for (int i = 0; i < 81; i++) if (in(mx - cx, my - cy, 8 + (i % 9) * MC, MY0 + (i / 9) * MC, MC, MC)) {
                if (m->st[i] == 0) { m->st[i] = 2; m->flags++; }
                else if (m->st[i] == 2) { m->st[i] = 0; m->flags--; }
            }
        }
        return;
    }
}

static void mouse_changed(int old) {
    if (cc_drag) { if (mbtn & 1) cc_slide(); else cc_drag = 0; }
    if (login) { if ((mbtn & 1) && !(old & 1)) on_down(); dirty = 1; return; }
    if ((mbtn & 1) && !(old & 1)) on_down();
    if ((mbtn & 2) && !(old & 2)) on_rdown();
    if (!(mbtn & 1)) {
        if (drag_win >= 0 && wins[drag_win].used && !wins[drag_win].max) {
            Win *w = &wins[drag_win];
            if (my < MBAR_H + 6) { w->rx = w->x; w->ry = w->y; w->rw = w->w; w->rh = w->h; w->x = RAILR; w->y = MBAR_H; w->w = SW - RAILR; w->h = DOCK_Y - MBAR_H; w->max = 1; snd_play(2); }
        }
        drag_win = -1; stroke = 0;
    }
    if (drag_win >= 0 && wins[drag_win].used) {
        Win *w = &wins[drag_win];
        w->x = mx - drag_dx; w->y = my - drag_dy;
        if (w->y < MBAR_H) w->y = MBAR_H;
        if (w->y > SH - 60) w->y = SH - 60;
        if (w->x < 80 - w->w) w->x = 80 - w->w;
        if (w->x > SW - 80) w->x = SW - 80;
    }
    if (stroke && (mbtn & 1)) {
        int a = top_active();
        if (a >= 0 && wins[a].type == APP_PAINT) {
            int cx, cy, cw, ch; client_rect(&wins[a], &cx, &cy, &cw, &ch);
            if (stroke == 1) paint_stroke_to(mx - cx - 8, my - cy - 80);
            else { for (int i = 0; i < PW * PH; i++) cv[i] = cvu[i]; shape_draw(sh_x, sh_y, mx - cx - 8, my - cy - 80); }
        } else stroke = 0;
    }
    dock_hover = dock_at(mx, my);
    dd_hover = dd_at(mx, my);
    if (menu_open) { int list[APP_COUNT], n = sm_list(list); sm_hover = sm_at(mx, my, list, n); }
    dirty = 1;
}

void gui_mouse_abs(int x, int y, int buttons) {
    int old = mbtn;
    mx = x < 0 ? 0 : x >= SW ? SW - 1 : x;
    my = y < 0 ? 0 : y >= SH ? SH - 1 : y;
    mbtn = buttons;
    mouse_changed(old);
}
void gui_mouse(int dx, int dy, int buttons) { gui_mouse_abs(mx + dx, my + dy, buttons); }

/* ================= ввод: клавиатура ================= */
static const u16 en_lo[59] = u"\0\033" u"1234567890-=\b\t" u"qwertyuiop[]\n" u"\0" u"asdfghjkl;'`" u"\0\\" u"zxcvbnm,./" u"\0*\0 ";
static const u16 en_hi[59] = u"\0\033" u"!@#$%^&*()_+\b\t" u"QWERTYUIOP{}\n" u"\0" u"ASDFGHJKL:\"~" u"\0|" u"ZXCVBNM<>?" u"\0*\0 ";
static const u16 ru_lo[59] = u"\0\033" u"1234567890-=\b\t" u"йцукенгшщзхъ\n" u"\0" u"фывапролджэё" u"\0\\" u"ячсмитьбю." u"\0*\0 ";
static const u16 ru_hi[59] = u"\0\033" u"!\"№;%:?*()_+\b\t" u"ЙЦУКЕНГШЩЗХЪ\n" u"\0" u"ФЫВАПРОЛДЖЭЁ" u"\0/" u"ЯЧСМИТЬБЮ," u"\0*\0 ";

static int is_letter(u16 c) { return (c >= 'a' && c <= 'z') || (c >= 0x430 && c <= 0x44F) || c == 0x451; }

static int note_match(NoteSt *n, int st) {
    if (st < 0 || st + n->qlen > n->len) return 0;
    for (int j = 0; j < n->qlen; j++) if (fold(n->text[st + j]) != fold(n->q[j])) return 0;
    return 1;
}
static void note_find(NoteSt *n) {
    if (!n->qlen) return;
    for (int k = 1; k <= n->len; k++) { int st = (n->pos + k) % (n->len + 1); if (note_match(n, st)) { n->pos = st; return; } }
}
void gui_char(u16 c) {
    if (!login && sp_open) { sp_key(c); return; }
    if (!login && (cc_open || nc_open) && c == 27) { panels_close(); dirty = 1; return; }
    int a = top_active();
    dirty = 1;
    if (login) { login_char(c); return; }
    if (pet_focus) { pet_key(c); return; }
    if (dd) { if (c == 27) dd = 0; return; }
    if (menu_open) {
        if (c == 27) sm_close();
        else if (c == '\n') { int list[APP_COUNT], n = sm_list(list); if (n) { int t = list[0]; sm_close(); open_app(t); } }
        else if (c == '\b') { if (sqlen) sqlen--; }
        else if (c >= 32 && c < 0xE000 && sqlen < 23) sq[sqlen++] = c;
        return;
    }
    if (a < 0) return;
    Win *w = &wins[a];
    switch (w->type) {
    case APP_TERM: {
        TermSt *t = &w->u.t;
        if (c == '\n') term_exec(w);
        else if ((c == K_UP || c == K_DOWN) && t->hn) {
            int np = t->hpos + (c == K_UP ? 1 : -1);
            if (np >= t->hn) np = t->hn - 1;
            while (t->len > 0) { t->len--; term_putc(t, '\b'); }
            t->hpos = np;
            if (np >= 0) for (int q = 0; q < t->hlen[np]; q++) { t->line[t->len++] = t->hist[np][q]; term_putc(t, t->hist[np][q]); }
        }
        else if (c == '\b') { if (t->len > 0) { t->len--; term_putc(t, '\b'); } }
        else if (c >= 32 && c < 0xE000 && t->len < LINEMAX) { t->line[t->len++] = c; term_putc(t, c); }
        break; }
    case APP_CALC: {
        CalcSt *k = &w->u.c;
        if (c >= '0' && c <= '9') calc_press(k, c - '0');
        else if (c == '+') calc_press(k, 10); else if (c == '-') calc_press(k, 11);
        else if (c == '*') calc_press(k, 12); else if (c == '/') calc_press(k, 13);
        else if (c == '=' || c == '\n') calc_press(k, 14);
        else if (c == 'c' || c == 'C' || c == 27) calc_press(k, 15);
        else if (c == '\b') calc_press(k, 16);
        break; }
    case APP_NOTE:
        if (c == K_UP || c == K_DOWN) note_vert(&w->u.n, (w->w - 2 - 36) / 8, c == K_UP ? -1 : 1);
        else if (w->u.n.finding) {
            NoteSt *n = &w->u.n;
            if (c == 27) n->finding = 0;
            else if (c == '\n') note_find(n);
            else if (c == '\b') { if (n->qlen) n->qlen--; }
            else if (c >= 32 && c < 0xE000 && n->qlen < 23) { n->q[n->qlen++] = c; n->pos = n->pos > 0 ? n->pos - 1 : 0; note_find(n); }
        }
        else note_key(&w->u.n, c);
        break;
    case APP_ABOUT: if (c == '\n' || c == 27) close_win(a); break;
    case APP_WEB: {
        int cw_, ch_, x_, y_; client_rect(w, &x_, &y_, &cw_, &ch_);
        if (c == K_DOWN) web_scroll(w, 40, ch_); else if (c == K_UP) web_scroll(w, -40, ch_);
        else if (c == K_END) web_scroll(w, 100000, ch_); else if (c == K_HOME) web_scroll(w, -100000, ch_);
        else if (c == '\b') web_back(&w->u.web);
        break; }
    case APP_SNAKE: {
        SnakeSt *s = &w->u.s;
        int d = dir_from_key(c);
        if (d >= 0) s->ndir = d;
        else if (!s->alive && (c == ' ' || c == '\n')) snake_new(s);
        else if (s->alive && (c == ' ' || c == 'p' || c == 'P' || c == 0x437 || c == 0x417)) s->paused ^= 1;
        break; }
    case APP_PIANO: {
        static const char *km = "awsedftgyhujkolp;";
        if (c >= 'A' && c <= 'Z') c = (u16)(c + 32);
        for (int i = 0; km[i]; i++) if (c == (u16)km[i]) { spk_note(i, 280); break; }
        break; }
    case APP_CRAFT: {
        CraftSt *cr = &w->u.cr;
        int fresh = now_ms >= cr->mvt;
        if (kk(c, 'w', 0x446) || c == K_UP) { if (fresh) cr->mvf = cr->mvs = 0; cr->mvf = 1; cr->mvt = now_ms + 180; }
        else if (kk(c, 's', 0x44B) || c == K_DOWN) { if (fresh) cr->mvf = cr->mvs = 0; cr->mvf = -1; cr->mvt = now_ms + 180; }
        else if (kk(c, 'a', 0x444)) { if (fresh) cr->mvf = cr->mvs = 0; cr->mvs = -1; cr->mvt = now_ms + 180; }
        else if (kk(c, 'd', 0x432)) { if (fresh) cr->mvf = cr->mvs = 0; cr->mvs = 1; cr->mvt = now_ms + 180; }
        else if (c == K_LEFT || kk(c, 'q', 0x439)) cr->yaw += 9;
        else if (c == K_RIGHT || kk(c, 'e', 0x443)) cr->yaw -= 9;
        else if (kk(c, 'r', 0x43A)) { cr->pitch += 6; if (cr->pitch > 60) cr->pitch = 60; }
        else if (kk(c, 'f', 0x430)) { cr->pitch -= 6; if (cr->pitch < -60) cr->pitch = -60; }
        else if (c == ' ') { if (cr->ground) cr->vz = 62; }
        else if (c >= '1' && c <= '7') cr->sel = c - '0';
        else if (kk(c, 'c', 0x441)) craft_craft(cr);
        else if (kk(c, 'n', 0x442)) craft_new(cr);
        break; }
    case APP_MEM: if (c == 'n' || c == 'N') mem_new(&w->u.mem); break;
    case APP_MAZE: maze_key(&w->u.mz, c); break;
    case APP_AI: ai_key(c); break;
    case APP_TETRIS: tt_key(&w->u.gm, c); break;
    case APP_BREAK: if (c == ' ' || c == '\n') bk_launch(&w->u.gm); break;
    case APP_FLAP: if (c == ' ' || c == K_UP || c == 'w' || c == 'W') fl_flap(&w->u.gm); break;
    case APP_PONG: {
        PongSt *g = &w->u.pg;
        if (c == K_UP || c == 'w' || c == 'W' || c == 0x446 || c == 0x426) g->py -= 20;
        else if (c == K_DOWN || c == 's' || c == 'S' || c == 0x44B || c == 0x42B) g->py += 20;
        else if (c == ' ' || c == 'n' || c == 'N') { if (g->over) pong_new(g); }
        if (g->py < 0) g->py = 0; if (g->py > PGH - 50) g->py = PGH - 50;
        break; }
    case APP_2048: {
        G48 *g = &w->u.g48;
        if (c == K_LEFT || c == 'a' || c == 'A' || c == 0x444 || c == 0x424) g48_move(g, 0);
        else if (c == K_RIGHT || c == 'd' || c == 'D' || c == 0x432 || c == 0x412) g48_move(g, 1);
        else if (c == K_UP || c == 'w' || c == 'W' || c == 0x446 || c == 0x426) g48_move(g, 2);
        else if (c == K_DOWN || c == 's' || c == 'S' || c == 0x44B || c == 0x42B) g48_move(g, 3);
        else if (c == 'n' || c == 'N') g48_new(g);
        break; }
    case APP_MINES: if (c == 'n' || c == 'N' || c == 0x442 || c == 0x422) mines_new(&w->u.m); break;
    case APP_TTT: if (c == 'n' || c == 'N' || c == 0x442 || c == 0x422) ttt_new(&w->u.g); break;
    case APP_PAINT: if (c == 'c' || c == 'C' || c == 0x441) for (int i = 0; i < PW * PH; i++) { cvu[i] = cv[i]; cv[i] = 15; } break;
    case APP_FILES: {
        ListSt *l = &w->u.l; int cnt = fs_count();
        if (c == K_DOWN && l->sel < cnt - 1) l->sel++;
        else if (c == K_UP && l->sel > 0) l->sel--;
        else if (c == '\n') { int f = fs_nth(l->sel); if (f >= 0) open_note_file(f); }
        else if (c == K_DEL) { int f = fs_nth(l->sel); if (f >= 0) { fs[f].used = 0; l->sel = -1; } }
        break; }
    case APP_TASKS: {
        ListSt *l = &w->u.l; int idxs[MAXW], n = task_list(idxs);
        if (c == K_DOWN && l->sel < n - 1) l->sel++;
        else if (c == K_UP && l->sel > 0) l->sel--;
        else if (c == K_DEL && l->sel >= 0 && l->sel < n) { close_win(idxs[l->sel]); l->sel = -1; }
        break; }
    }
}

static void toggle_start(void) { if (login) return; panels_close(); if (menu_open) sm_close(); else sm_open(); dirty = 1; }

void gui_scancode(u8 sc, int ext, int up) {
    static const u8 numpad[] = "789-456+1230.";
    int bit = 0;
    if (!ext && sc == 0x2A) bit = 1; else if (!ext && sc == 0x36) bit = 2;
    else if (sc == 0x1D) bit = 4; else if (sc == 0x38) bit = 8;
    if (bit) {
        if (up) mods &= ~bit;
        else if (!(mods & bit)) {
            mods |= bit;
            if (((bit & 3) && (mods & 12)) || ((bit & 12) && (mods & 3))) { lang ^= 1; dirty = 1; }
        }
        return;
    }
    if (up) return;
    if (!ext && sc == 0x3A) { caps ^= 1; return; }
    int shift = (mods & 3) != 0;

    if (ext) {
        switch (sc) {
        case 0x48: gui_char(K_UP); break;    case 0x50: gui_char(K_DOWN); break;
        case 0x4B: gui_char(K_LEFT); break;  case 0x4D: gui_char(K_RIGHT); break;
        case 0x53: gui_char(K_DEL); break;   case 0x47: gui_char(K_HOME); break;
        case 0x4F: gui_char(K_END); break;   case 0x1C: gui_char('\n'); break;
        case 0x35: gui_char('/'); break;
        case 0x5B: case 0x5C: toggle_start(); break;
        }
        return;
    }
    if ((mods & 8) && sc == 0x0F) {
        for (int k = 0; k < nz; k++) if (!wins[zo[k]].min) { front(zo[k]); break; }
        dirty = 1; return;
    }
    if ((mods & 8) && sc == 0x3E) { int a = top_active(); if (a >= 0) close_win(a); return; }
    if ((mods & 4) && sc == 0x39) { if (!login) open_panel(3); return; }
    if ((mods & 4) && sc == 0x01) { toggle_start(); return; }
    if (mods & 4) {
        if (sc == 0x2C) { int a = top_active(); if (a >= 0 && wins[a].type == APP_PAINT) for (int i = 0; i < PW * PH; i++) { u8 t = cv[i]; cv[i] = cvu[i]; cvu[i] = t; } dirty = 1; }
        if (sc == 0x21) { int a = top_active(); if (a >= 0 && wins[a].type == APP_NOTE) { wins[a].u.n.finding = 1; wins[a].u.n.qlen = 0; } dirty = 1; }
        if (sc == 0x31) { int a = top_active(); if (a >= 0 && wins[a].type == APP_NOTE) { NoteSt *n = &wins[a].u.n; n->len = n->pos = 0; n->fid = -1; set_title(&wins[a], "Блокнот", 0); } dirty = 1; }
        if (sc == 0x1F) { int a = top_active(); if (a >= 0 && wins[a].type == APP_NOTE) note_save(&wins[a]); dirty = 1; }
        return;
    }
    if (sc >= 0x47 && sc <= 0x53) { gui_char(numpad[sc - 0x47]); return; }
    if (sc >= 59) return;
    const u16 *lo = lang ? ru_lo : en_lo, *hi = lang ? ru_hi : en_hi;
    u16 c = lo[sc];
    if (is_letter(c)) { if (shift ^ caps) c = hi[sc]; }
    else if (shift) c = hi[sc];
    if (c) gui_char(c);
}

/* ================= жизненный цикл ================= */
void gui_init(u32 *target, u32 *wallbuf, u32 *tmp) {
    gfx = target; wall = wallbuf; tmpb = tmp;
    set_theme(0);
    plat_time(&clk_h, &clk_m, &clk_s);
    plat_date(&clk_d, &clk_mo, &clk_y);
    for (int i = 0; i < PW * PH; i++) cv[i] = cvu[i] = 15;
    for (u32 i = 0; i < sizeof(Win) * MAXW; i++) ((u8 *)wins)[i] = 0;
    p_col = 0;
    fs_init();
    snd_play(3);
    dirty = 1;
}

void gui_tick(u32 ms) {
    now_ms = ms;
    ai_tick();
    if (warn_txt[0] || now_ms - pn_t0 < 260) dirty = 1;
    if (!login && (ms / 110) != pet_frame) { pet_frame = ms / 110; dirty = 1; }
    if (ms - fps_t0 >= 1000) { fps_t0 = ms; fps_cur = (fps_cur + 1) % 60; fps_hist[fps_cur] = fps_cnt; fps_cnt = 0; }
    for (int i = 0; i < MAXW; i++) if (wins[i].used && wins[i].type == APP_TIMER) tm_bg(&wins[i].u.gm);
    if (!login) { if (ms - fade_t0 < 650 || ms - bounce_t0 < 760 || (menu_open && ms - sm_t0 < 300)) dirty = 1;
        for (int i = 0; i < MAXW; i++) if (wins[i].used && ms - wins[i].t0 < 300) dirty = 1; }
    if (snd_cur && ms >= snd_next) {
        if (!snd_cur[snd_i]) { plat_beep(0); snd_cur = 0; }
        else { plat_beep(snd_cur[snd_i]); snd_next = ms + snd_cur[snd_i + 1]; snd_i += 2; }
    }
    if (exit_pend && !exit_req && !snd_cur && ms >= exit_t) exit_req = exit_pend;
    if (spk_sem >= 0 && ms >= spk_off) { plat_beep(0); spk_sem = -1; dirty = 1; }
    if (pl_tune >= 0 && ms >= pl_next) {
        int n = TUNES[pl_tune][pl_pos];
        if (n < 0) pl_tune = -1; else { spk_note(n, TUNE_MS[pl_tune] - 40u); pl_next = ms + TUNE_MS[pl_tune]; pl_pos++; }
    }
    int b = (ms / 500) & 1;
    if (b != blink) { blink = b; dirty = 1; }
    if (ms / 1000 != last_sec) { last_sec = ms / 1000; dirty = 1; }
    if (ms - last_clock_ms >= 500) {
        last_clock_ms = ms;
        int h, m, s; plat_time(&h, &m, &s);
        if (m != clk_m || h != clk_h || s != clk_s) dirty = 1;
        clk_h = h; clk_m = m; clk_s = s;
        plat_date(&clk_d, &clk_mo, &clk_y);
    }
    { static u32 last_save; if (ms - last_save >= 1500) { last_save = ms; gui_flush(); } }
    if (sw_run && ms / 100 != last_sw) { last_sw = ms / 100; dirty = 1; }
    int a = top_active();
    for (int i = 0; i < MAXW; i++) {
        Win *w = &wins[i];
        if (w->used && !w->min) {
            if (w->type == APP_CRAFT) { CraftSt *c = &w->u.cr; int n = 0; while (ms - c->last >= 25 && n < 4) { c->last += 25; craft_step(c, ms); n++; } if (ms - c->last > 200) c->last = ms; dirty = 1; }
            else if (w->type == APP_MEM) { MemSt *m = &w->u.mem; if (m->lock && ms >= m->until) { for (int k = 0; k < 16; k++) if (m->st[k] == 1) m->st[k] = 0; m->lock = 0; m->first = -1; dirty = 1; } }
            else if (w->type == APP_TETRIS && i == a) tt_tick(&w->u.gm, ms);
            else if (w->type == APP_BREAK && i == a) { int cx_, cy_, cw_, ch_; client_rect(w, &cx_, &cy_, &cw_, &ch_); bk_tick(&w->u.gm, ms, in(mx, my, cx_, cy_ + 38, cw_, 300) ? mx - (cx_ + (cw_ - BKW) / 2) : -1); }
            else if (w->type == APP_FLAP && i == a) fl_tick(&w->u.gm, ms);
            else if (w->type == APP_TIMER) { if (w->u.gm.a[1] || w->u.gm.a[5]) dirty = 1; }
            else if (w->type == APP_MON) { dirty = 1; }
            else if (w->type == APP_PONG && i == a) {
                PongSt *g = &w->u.pg; int n = 0;
                { int cx_, cy_, cw_, ch_; client_rect(w, &cx_, &cy_, &cw_, &ch_);
                  if (in(mx, my, cx_ + 10, cy_ + 40, PGW, PGH)) { g->py = my - cy_ - 40 - 25; if (g->py < 0) g->py = 0; if (g->py > PGH - 50) g->py = PGH - 50; } }
                while (ms - g->last >= 20 && n < 4) { g->last += 20; pong_step(g); n++; }
                if (ms - g->last > 200) g->last = ms; dirty = 1;
            }
        }
        if (!w->used || w->type != APP_SNAKE || i != a) continue;
        SnakeSt *s = &w->u.s;
        if (s->alive && !s->paused && ms - s->last >= (u32)snake_period(s)) { s->last = ms; snake_step(s); dirty = 1; }
    }
}
int gui_dirty(void) { return dirty; }
int gui_exit_request(void) { return exit_req; }
