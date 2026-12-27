/* FFract: working out a picture, a little at a time.
 * Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see LICENSE) */
#include "FFRACT.H"

int iter16_0(const POINT *), iter16_1(const POINT *), iter16_2(const POINT *);
int iter32_0(const POINT *), iter32_1(const POINT *), iter32_2(const POINT *);
int iter20_0(const POINT *), iter20_1(const POINT *), iter20_2(const POINT *);
int iterfp_0(const POINT *), iterfp_1(const POINT *), iterfp_2(const POINT *);
typedef int (*ITER)(const POINT *);
static const ITER iters[4][3] =
{
    { iter16_0, iter16_1, iter16_2 }, { iter32_0, iter32_1, iter32_2 }, { iter20_0, iter20_1, iter20_2 }, { iterfp_0, iterfp_1, iterfp_2 }
};
VIEW view;
short engine, quick = 1;
const char *const kind_names[KINDS] = { "Mandelbrot", "Julia", "Burning ship", "Tricorn" };
const char *const engine_names[4] = { "", "16 bits", "32 bits", "68882" };
enum { TILE = 32, COARSE = 8 };

/* ---- the machine ---- */

static long cookie_, value_;

static long look_cookie(void)
{
    const long *p = *(const long **)0x5a0;
    value_ = 0;
    for (; p && *p; p += 2)
    {
        if (*p == cookie_)
        {
            value_ = p[1];
        }
    }
    return 0;
}

static long cookie(long name)
{
    cookie_ = name;
    Supexec(look_cookie);
    return value_;
}

int has_fpu(void)
{
    static int known = -1;
    if (known < 0)
    {
        long v = cookie(0x5f465055L) >> 16;     /* _FPU: 2, 3 a 68881; 4 to 7 a 68881 or 68882; 8 and up a 68040 */
        known = v > 1;
    }
    return known;
}

static long hz;

static long look_hz(void)
{
    hz = *(const long *)0x4ba;
    return 0;
}

long ticks_now(void)
{
    Supexec(look_hz);
    return hz;
}

/* ---- the view ---- */

void view_all(VIEW *v, int kind)
{
    v->kind = kind;
    v->x = kind == MANDELBROT ? -0.7 : kind == SHIP ? -0.4 : kind == TRICORN ? -0.2 : 0;
    v->y = kind == SHIP ? 0.4 : 0;              /* the ship floats with its masts up: y grows downwards in it */
    v->w = kind == JULIA ? 3.6 : 4.0;
}

long steps_for(const VIEW *v)
{
    double w = v->w > 4 ? 4 : v->w;
    long n;
    if (v->most)
    {
        return v->most;
    }
    n = 60 + (long)(32 * log2(4 / w));
    return n > 5000 ? 5000 : n;
}

/* ---- one dot ---- */

typedef struct
{
    POINT point;
    struct { short x0, y0, x1, y1, all, x, y; } todo[64];        /* x, y: how far it is */
    short ntodo;
    long done;                                  /* dots that are not in the picture's number yet */
} HAND;                                         /* what one that works needs for itself */
static HAND first;                              /* the only one, unless work_together is used */

static int dot(PICTURE *k, HAND *m, int i, int j)
{
    unsigned short *d = &k->dot[(long)j * k->w + i];
    double x, y;
    if (*d != NOT_YET)
    {
        return 0;
    }
    m->done++;
    x = k->xs[i];
    y = k->ys[j];
    if (k->engine == E_FPU)
    {
        if (k->v.kind == JULIA)
        {
            m->point.fzr = x;
            m->point.fzi = y;
        }
        else
        {
            m->point.fcr = x;
            m->point.fci = y;
        }
    }
    else
    {
        long lx = k->lx[i], ly = k->ly[j];
        if (lx == 0x7fffffffL || ly == 0x7fffffffL)            /* too far out for these numbers: gone at once */
        {
            *d = k->v.kind != JULIA;
            return 1;
        }
        if (k->v.kind == JULIA)
        {
            m->point.zr = lx;
            m->point.zi = ly;
        }
        else
        {
            m->point.cr = lx;
            m->point.ci = ly;
        }
    }
    *d = (unsigned short)k->iter(&m->point);
    return *d + 6;
}

static long fixed(double v, int bits)
{
    return v > 7 || v < -7 ? 0x7fffffffL : (long)floor(v * (1L << bits) + 0.5);
}

int work_begin(PICTURE *k, const VIEW *v, int w, int h, double tall)
{
    double step = v->w / w;
    int i, bits, want = engine;
    work_end(k);
    k->v = *v;
    k->w = w;
    k->h = h;
    k->all = (long)w * h;
    k->fast = cookie(0x5f435055L) >= 20;        /* _CPU */
    k->dot = malloc(k->all * sizeof *k->dot);
    k->xs = malloc(w * sizeof(double));
    k->ys = malloc(h * sizeof(double));
    k->lx = malloc(w * sizeof(long));
    k->ly = malloc(h * sizeof(long));
    if (!k->dot || !k->xs || !k->ys || !k->lx || !k->ly)
    {
        work_end(k);
        return 0;
    }
    memset(k->dot, 0xff, k->all * sizeof *k->dot);
    if (want == E_FPU && !has_fpu())
    {
        want = E_BEST;
    }
    if (want == E_BEST)                         /* the quickest one that is exact enough */
    {
        want = step > 0.002 ? E_16 : step > 3e-8 ? E_32 : has_fpu() ? E_FPU : E_32;
    }
    k->engine = want;
    k->deep = step < (want == E_16 ? 0.0005 : want == E_32 ? 8e-9 : 1e-15);
    k->most = steps_for(v);
    bits = want == E_16 ? 12 : 28;
    k->iter = iters[want == E_16 ? 0 : want == E_FPU ? 3 : k->fast ? 2 : 1][v->kind == SHIP ? 1 : v->kind == TRICORN ? 2 : 0];
    for (i = 0; i < w; i++)
    {
        k->xs[i] = v->x + (i - w / 2) * step;
        k->lx[i] = fixed(k->xs[i], bits);
    }
    for (i = 0; i < h; i++)
    {
        k->ys[i] = v->kind == SHIP ? -v->y + (i - h / 2) * step * tall : v->y - (i - h / 2) * step * tall;
        k->ly[i] = fixed(k->ys[i], bits);
    }
    memset(&k->start, 0, sizeof k->start);
    if (v->kind == JULIA)
    {
        k->start.fcr = v->jx;
        k->start.fci = v->jy;
        k->start.cr = fixed(v->jx, bits);
        k->start.ci = fixed(v->jy, bits);
        if (k->start.cr == 0x7fffffffL || k->start.ci == 0x7fffffffL)
        {
            k->start.cr = k->start.ci = 7L << bits;
        }
    }
    k->start.most = k->most;
    first.point = k->start;
    first.ntodo = 0;
    first.done = 0;
    k->coarse = 1;
    k->tile_x = k->tile_y = 0;
    k->done = k->ticks = 0;
    k->px0 = k->py0 = 0;
    k->px1 = k->py1 = -1;
    return 1;
}

void work_end(PICTURE *k)
{
    free(k->dot);
    free(k->xs);
    free(k->ys);
    free(k->lx);
    free(k->ly);
    memset(k, 0, sizeof *k);
}

thr_mutex part_lock;

static void touched(PICTURE *k, int x0, int y0, int x1, int y1)
{
    thr_lock(&part_lock);
    if (k->px1 < k->px0)
    {
        k->px0 = x0;
        k->py0 = y0;
        k->px1 = x1;
        k->py1 = y1;
    }
    else
    {
        k->px0 = x0 < k->px0 ? x0 : k->px0;
        k->py0 = y0 < k->py0 ? y0 : k->py0;
        k->px1 = x1 > k->px1 ? x1 : k->px1;
        k->py1 = y1 > k->py1 ? y1 : k->py1;
    }
    thr_unlock(&part_lock);
}

static void push(HAND *m, int x0, int y0, int x1, int y1, int all)
{
    if (x0 <= x1 && y0 <= y1 && m->ntodo < 64)
    {
        int i = m->ntodo++;
        m->todo[i].x0 = x0;
        m->todo[i].y0 = y0;
        m->todo[i].x1 = x1;
        m->todo[i].y1 = y1;
        m->todo[i].all = all;
        m->todo[i].x = x0;
        m->todo[i].y = y0;
    }
}

/* the edge of the box is known: fills it if all of it is the same, or cuts it into four */
static void inside(PICTURE *k, HAND *m, int x0, int y0, int x1, int y1)
{
    unsigned short *a = &k->dot[(long)y0 * k->w], *b = &k->dot[(long)y1 * k->w], c = a[x0];
    int x, y, same = quick;
    for (x = x0; same && x <= x1; x++)
    {
        same = a[x] == c && b[x] == c;
    }
    for (y = y0; same && y <= y1; y++)
    {
        same = k->dot[(long)y * k->w + x0] == c && k->dot[(long)y * k->w + x1] == c;
    }
    if (same)
    {
        for (y = y0 + 1; y < y1; y++)
        {
            unsigned short *d = &k->dot[(long)y * k->w];
            for (x = x0 + 1; x < x1; x++)
            {
                m->done += d[x] == NOT_YET;
                d[x] = c;
            }
        }
    }
    else if (x1 - x0 < 6 || y1 - y0 < 6)
    {
        push(m, x0 + 1, y0 + 1, x1 - 1, y1 - 1, 1);
    }
    else
    {
        int mx = (x0 + x1) / 2, my = (y0 + y1) / 2;
        push(m, mx, my, x1, y1, 0);
        push(m, x0, my, mx, y1, 0);
        push(m, mx, y0, x1, my, 0);
        push(m, x0, y0, mx, my, 0);
    }
}

/* the next dots of the box that is to be done: as many as may be done without a look at the clock */
static void one_box(PICTURE *k, HAND *m, long *spent)
{
    int t = m->ntodo - 1, x0 = m->todo[t].x0, y0 = m->todo[t].y0, x1 = m->todo[t].x1, y1 = m->todo[t].y1, x = m->todo[t].x, y = m->todo[t].y;
    long used = 0;
    if (m->todo[t].all)
    {
        for (; y <= y1 && used < 1000; y++, x = x0)
        {
            for (; x <= x1 && used < 1000; x++)
            {
                used += dot(k, m, x, y);
            }
            if (x <= x1)                        /* in the middle of a line */
            {
                break;
            }
        }
        if (y > y1)
        {
            m->ntodo--;
        }
    }
    else                                        /* its edge: above and below, then left and right. y counts in which half it is */
    {
        if (y == y0)
        {
            for (; x <= x1 && used < 1000; x++)
            {
                used += dot(k, m, x, y0);
                used += dot(k, m, x, y1);
            }
            if (x > x1)
            {
                y++;
            }
        }
        for (; y > y0 && y < y1 && used < 1000; y++)
        {
            used += dot(k, m, x0, y);
            used += dot(k, m, x1, y);
        }
        if (y >= y1 && x > x1)
        {
            m->ntodo--;
            inside(k, m, x0, y0, x1, y1);
            *spent += used;
            return;
        }
    }
    m->todo[t].x = x;
    m->todo[t].y = y;
    *spent += used;
}

/* 0: all is done. First every eighth dot, which shows what is coming; then in boxes */
static int one_more(PICTURE *k, HAND *m, long *spent)
{
    if (k->coarse)
    {
        int i = k->tile_x, j = k->tile_y;       /* those of the tiles are not needed yet */
        if (j >= k->h)
        {
            k->coarse = 0;
            k->tile_x = k->tile_y = 0;
            return 1;
        }
        *spent += dot(k, m, i, j);
        touched(k, i, j, i + COARSE - 1 < k->w ? i + COARSE - 1 : k->w - 1, j + COARSE - 1 < k->h ? j + COARSE - 1 : k->h - 1);
        k->tile_x += COARSE;
        if (k->tile_x >= k->w)
        {
            k->tile_x = 0;
            k->tile_y += COARSE;
        }
        return 1;
    }
    if (!m->ntodo)
    {
        int x1, y1;
        if (k->tile_y >= k->h)
        {
            return 0;
        }
        x1 = k->tile_x + TILE - 1 < k->w ? k->tile_x + TILE - 1 : k->w - 1;
        y1 = k->tile_y + TILE - 1 < k->h ? k->tile_y + TILE - 1 : k->h - 1;
        push(m, k->tile_x, k->tile_y, x1, y1, 0);
        return 1;
    }
    one_box(k, m, spent);
    if (!m->ntodo)                              /* a tile is ready */
    {
        touched(k, k->tile_x, k->tile_y, k->tile_x + TILE - 1 < k->w ? k->tile_x + TILE - 1 : k->w - 1, k->tile_y + TILE - 1 < k->h ? k->tile_y + TILE - 1 : k->h - 1);
        k->tile_x += TILE;
        if (k->tile_x >= k->w)
        {
            k->tile_x = 0;
            k->tile_y += TILE;
        }
    }
    return 1;
}

int work_on(PICTURE *k, long ticks)
{
    long begin = ticks_now(), spent = 0, look = 0;
    int more = k->dot != NULL;
    while (more)
    {
        more = one_more(k, &first, &spent);
        if (spent - look > 1000)                /* the clock is not asked for every dot; and if it stands still, that is enough for once too */
        {
            look = spent;
            if (ticks_now() - begin >= ticks || spent > 400000L)
            {
                break;
            }
        }
    }
    k->done += first.done;
    first.done = 0;
    k->ticks += ticks_now() - begin;
    return more;
}

/* ---- on several processors: each piece has its own HAND, and no two write the same dot ---- */

static struct { int (*go_on)(void); } together;

static void add(PICTURE *k, const HAND *m)
{
    thr_lock(&part_lock);
    k->done += m->done;
    thr_unlock(&part_lock);
}

static void coarse_row(int n, void *p)
{
    PICTURE *k = p;
    HAND m;
    int i, j = n * COARSE;
    if (!together.go_on())
    {
        return;
    }
    m.point = k->start;
    m.done = 0;
    for (i = 0; i < k->w; i += COARSE)
    {
        dot(k, &m, i, j);
    }
    add(k, &m);
    touched(k, 0, j, k->w - 1, j + COARSE - 1 < k->h ? j + COARSE - 1 : k->h - 1);
}

static void tile(int n, void *p)
{
    PICTURE *k = p;
    HAND m;
    int cols = (k->w + TILE - 1) / TILE, x0 = n % cols * TILE, y0 = n / cols * TILE;
    int x1 = x0 + TILE - 1 < k->w ? x0 + TILE - 1 : k->w - 1, y1 = y0 + TILE - 1 < k->h ? y0 + TILE - 1 : k->h - 1;
    long spent = 0;
    if (!together.go_on())
    {
        return;
    }
    m.point = k->start;
    m.ntodo = 0;
    m.done = 0;
    push(&m, x0, y0, x1, y1, 0);
    while (m.ntodo)
    {
        one_box(k, &m, &spent);
        if (spent > 200000)                     /* a deep one: the user may not want to wait for it */
        {
            spent = 0;
            if (!together.go_on())
            {
                break;
            }
        }
    }
    add(k, &m);
    touched(k, x0, y0, x1, y1);
}

void work_together(PICTURE *k, int (*go_on)(void))
{
    long begin = ticks_now();
    together.go_on = go_on;
    work_all((k->h + COARSE - 1) / COARSE, coarse_row, k);
    work_all(((k->w + TILE - 1) / TILE) * ((k->h + TILE - 1) / TILE), tile, k);
    k->ticks += ticks_now() - begin;
}
