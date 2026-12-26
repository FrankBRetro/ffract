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

static ITER iter;
static POINT point;

static int dot(PICTURE *k, int i, int j)
{
    unsigned short *d = &k->dot[(long)j * k->w + i];
    double x, y;
    if (*d != NOT_YET)
    {
        return 0;
    }
    k->done++;
    x = k->xs[i];
    y = k->ys[j];
    if (k->engine == E_FPU)
    {
        if (k->v.kind == JULIA)
        {
            point.fzr = x;
            point.fzi = y;
        }
        else
        {
            point.fcr = x;
            point.fci = y;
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
            point.zr = lx;
            point.zi = ly;
        }
        else
        {
            point.cr = lx;
            point.ci = ly;
        }
    }
    *d = (unsigned short)iter(&point);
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
    iter = iters[want == E_16 ? 0 : want == E_FPU ? 3 : k->fast ? 2 : 1][v->kind == SHIP ? 1 : v->kind == TRICORN ? 2 : 0];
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
    memset(&point, 0, sizeof point);
    if (v->kind == JULIA)
    {
        point.fcr = v->jx;
        point.fci = v->jy;
        point.cr = fixed(v->jx, bits);
        point.ci = fixed(v->jy, bits);
        if (point.cr == 0x7fffffffL || point.ci == 0x7fffffffL)
        {
            point.cr = point.ci = 7L << bits;
        }
    }
    point.most = k->most;
    k->coarse = 1;
    k->at = 0;
    k->ntodo = 0;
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

static void push(PICTURE *k, int x0, int y0, int x1, int y1, int all)
{
    if (x0 <= x1 && y0 <= y1 && k->ntodo < 64)
    {
        int i = k->ntodo++;
        k->todo[i].x0 = x0;
        k->todo[i].y0 = y0;
        k->todo[i].x1 = x1;
        k->todo[i].y1 = y1;
        k->todo[i].all = all;
        k->todo[i].at = 0;
    }
}

/* the edge of the box is known: fills it if all of it is the same, or cuts it into four */
static void inside(PICTURE *k, int x0, int y0, int x1, int y1)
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
                k->done += d[x] == NOT_YET;
                d[x] = c;
            }
        }
    }
    else if (x1 - x0 < 6 || y1 - y0 < 6)
    {
        push(k, x0 + 1, y0 + 1, x1 - 1, y1 - 1, 1);
    }
    else
    {
        int mx = (x0 + x1) / 2, my = (y0 + y1) / 2;
        push(k, mx, my, x1, y1, 0);
        push(k, x0, my, mx, y1, 0);
        push(k, mx, y0, x1, my, 0);
        push(k, x0, y0, mx, my, 0);
    }
}

/* 0: all is done. First every eighth dot, which shows what is coming; then in boxes */
static int one_more(PICTURE *k, long *spent)
{
    if (k->coarse)
    {
        long cols = (k->w + COARSE - 1) / COARSE;
        int i = (int)(k->at % cols) * COARSE, j = (int)(k->at / cols) * COARSE;
        if (j >= k->h)
        {
            k->coarse = 0;
            k->at = 0;
            return 1;
        }
        *spent += dot(k, i, j);
        touched(k, i, j, i + COARSE - 1 < k->w ? i + COARSE - 1 : k->w - 1, j + COARSE - 1 < k->h ? j + COARSE - 1 : k->h - 1);
        k->at++;
        return 1;
    }
    if (!k->ntodo)
    {
        int x1, y1;
        if (k->tile_y >= k->h)
        {
            return 0;
        }
        x1 = k->tile_x + TILE - 1 < k->w ? k->tile_x + TILE - 1 : k->w - 1;
        y1 = k->tile_y + TILE - 1 < k->h ? k->tile_y + TILE - 1 : k->h - 1;
        push(k, k->tile_x, k->tile_y, x1, y1, 0);
        return 1;
    }
    {
        int t = k->ntodo - 1, x0 = k->todo[t].x0, y0 = k->todo[t].y0, x1 = k->todo[t].x1, y1 = k->todo[t].y1, w = x1 - x0 + 1, h = y1 - y0 + 1;
        long at = k->todo[t].at++;
        if (k->todo[t].all)
        {
            if (at < (long)w * h)
            {
                *spent += dot(k, x0 + (int)(at % w), y0 + (int)(at / w));
                return 1;
            }
            k->ntodo--;
        }
        else
        {
            if (at < 2L * (w + h))
            {
                int n = (int)at;
                *spent += n < w ? dot(k, x0 + n, y0) : n < 2 * w ? dot(k, x0 + n - w, y1) : n < 2 * w + h ? dot(k, x0, y0 + n - 2 * w) : dot(k, x1, y0 + n - 2 * w - h);
                return 1;
            }
            k->ntodo--;
            inside(k, x0, y0, x1, y1);
        }
        if (!k->ntodo)                          /* a tile is ready */
        {
            touched(k, k->tile_x, k->tile_y, k->tile_x + TILE - 1 < k->w ? k->tile_x + TILE - 1 : k->w - 1, k->tile_y + TILE - 1 < k->h ? k->tile_y + TILE - 1 : k->h - 1);
            k->tile_x += TILE;
            if (k->tile_x >= k->w)
            {
                k->tile_x = 0;
                k->tile_y += TILE;
            }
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
        more = one_more(k, &spent);
        if (spent - look > 1000)                /* the clock is not asked for every dot; and if it stands still, that is enough for once too */
        {
            look = spent;
            if (ticks_now() - begin >= ticks || spent > 400000L)
            {
                break;
            }
        }
    }
    k->ticks += ticks_now() - begin;
    return more;
}
