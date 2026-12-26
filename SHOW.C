/* FFract: colours, and the picture on the screen and in files.
 * Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see LICENSE) */
#include "FFRACT.H"

short palette, spread = 6, own_pens = 1;
enum { SHADES = 228, FIRST = 16, ROWS = 32 };   /* the pens 16 to 243: the themes, looks and see-through windows have those behind them */
static unsigned char *look;                     /* what stands in the screen's memory for a number of steps */
static unsigned char *pen;                      /* and the pen */
static long nlook;
static short old[256][3];
static int set, planes;                         /* 1 to 8: planes; 16, 32: a word or a long for each dot; 0: something else, or no memory for more */
static unsigned long *dots;                     /* 16 and 32: what stands for a number of steps */

/* from colour to colour, 0 to 1000 */
static const short ramps[PALETTES][9][3] =
{
    { { 100, 0, 400 }, { 0, 200, 1000 }, { 0, 800, 900 }, { 0, 900, 200 }, { 900, 950, 0 }, { 1000, 500, 0 }, { 950, 0, 100 }, { 700, 0, 700 }, { 100, 0, 400 } },
    { { 150, 0, 0 }, { 600, 0, 0 }, { 1000, 200, 0 }, { 1000, 600, 0 }, { 1000, 950, 300 }, { 1000, 1000, 850 }, { 1000, 700, 0 }, { 700, 150, 0 }, { 150, 0, 0 } },
    { { 0, 0, 250 }, { 0, 150, 600 }, { 0, 400, 900 }, { 200, 750, 1000 }, { 850, 1000, 1000 }, { 300, 900, 850 }, { 0, 600, 700 }, { 0, 250, 500 }, { 0, 0, 250 } },
    { { 50, 200, 50 }, { 0, 400, 100 }, { 250, 650, 0 }, { 700, 850, 100 }, { 1000, 950, 500 }, { 750, 600, 200 }, { 450, 300, 100 }, { 150, 250, 50 }, { 50, 200, 50 } },
    { { 150, 150, 150 }, { 350, 350, 350 }, { 550, 550, 550 }, { 800, 800, 800 }, { 1000, 1000, 1000 }, { 800, 800, 800 }, { 550, 550, 550 }, { 350, 350, 350 }, { 150, 150, 150 } }
};

static void shade(int n, int of, short *rgb)
{
    long at = n * 8L * 256 / of;
    int i = (int)(at >> 8), f = (int)(at & 255), k;
    for (k = 0; k < 3; k++)
    {
        rgb[k] = ramps[palette][i][k] + (short)((ramps[palette][i + 1][k] - ramps[palette][i][k]) * (long)f / 256);
    }
}

/* how many pens there are for it, and which one is number i. With 16 the two greys stay as they are: windows are made of them */
static int pen_at(int i)
{
    return app_colours >= 256 ? FIRST + i : i < 6 ? 2 + i : 4 + i;
}

static int pens(void)
{
    if (app_colours >= 256)
    {
        return SHADES;
    }
    return app_colours >= 16 ? 12 : app_colours == 4 ? 2 : 1;
}

void colours_make(void)
{
    static const unsigned char hard16[16] = { 0, 15, 1, 2, 4, 6, 3, 5, 7, 8, 9, 10, 12, 14, 11, 13 }, hard4[4] = { 0, 3, 1, 2 };
    long most = steps_for(&view), i;
    int n = pens(), k;
    short out[57];
    vq_extnd(app_vdi, 1, out);                  /* not from the number of pens: a screen with 32 bits has 256 of them too */
    planes = out[4] == 1 || out[4] == 2 || out[4] == 4 || out[4] == 8 || out[4] == 16 || out[4] == 32 ? out[4] : 0;
    if (most + 1 > nlook)
    {
        free(look);
        free(pen);
        free(dots);
        dots = planes > 8 ? malloc((most + 1) * sizeof *dots) : NULL;
        look = malloc(most + 1);
        pen = malloc(most + 1);
        nlook = look && pen ? most + 1 : 0;
        if (!nlook)
        {
            free(look);
            free(pen);
            free(dots);
            look = pen = NULL;
            dots = NULL;
            return;
        }
    }
    for (i = 0; i <= most; i++)
    {
        k = app_colours == 2 ? !(i & 1) : app_colours == 4 ? (i % 3 ? (int)(i % 3) + 1 : 0) : pen_at((int)(i * (app_colours >= 256 ? spread : 1) % n));
        k = i == most ? BLACK : k;
        pen[i] = k;
        if (dots)
        {
            short c[3];
            c[0] = c[1] = c[2] = 0;
            if (i < most)
            {
                shade((int)(i * spread % n), n, c);
            }
            for (k = 0; k < 3; k++)
            {
                c[k] = (short)(c[k] * 255L / 1000);
            }
            dots[i] = planes == 16 ? (unsigned long)((c[0] & 0xf8) << 8 | (c[1] & 0xf8) << 3 | c[2] >> 3) : (unsigned long)c[0] << 16 | c[1] << 8 | c[2];
            k = pen[i];
        }
        look[i] = planes == 4 ? hard16[k & 15] : planes == 2 ? hard4[k & 3] : planes == 8 && k == 1 ? 255 : k;
    }
    if (set)
    {
        set = 0;
        colours_set(1);
    }
}

void colours_set(int on)
{
    int n = pens(), i;
    short rgb[3];
    if (app_colours < 16 || (app_colours < 256 && !own_pens && !set) || on == set)
    {
        return;
    }
    for (i = 0; i < n; i++)
    {
        if (on)
        {
            static int kept;
            if (!kept)                          /* only once: they are others from now on */
            {
                int k;
                for (k = 0; k < n; k++)
                {
                    vq_color(app_vdi, pen_at(k), 0, old[k]);
                }
                kept = 1;
            }
            shade(i, n, rgb);
            vs_color(app_vdi, pen_at(i), rgb);
        }
        else
        {
            vs_color(app_vdi, pen_at(i), old[i]);
        }
    }
    set = on;
}

/* ---- on the screen ---- */

/* what is not known yet looks like the dot at the corner of its box */
static int steps_at(const PICTURE *k, int x, int y)
{
    unsigned short d = k->dot[(long)y * k->w + x];
    if (d == NOT_YET)
    {
        d = k->dot[(long)(y & ~7) * k->w + (x & ~7)];
    }
    return d;
}

/* line by line, for screens without a palette, and if there is no memory for more */
static void show_runs(PICTURE *k, int x, int y, int w, int h)
{
    int i, j, from;
    draw_pattern(SOLID);
    for (j = y; j < y + h; j++)
    {
        for (i = x; i < x + w; i = from)
        {
            int d = steps_at(k, i, j), c = d == NOT_YET ? WHITE : pen[d];
            for (from = i + 1; from < x + w; from++)
            {
                int e = steps_at(k, from, j);
                if ((e == NOT_YET ? WHITE : pen[e]) != c)
                {
                    break;
                }
            }
            draw_color(c);
            draw_box(i, j, from - i, 1);
        }
    }
}

/* 16 and 32 bits: dot after dot. 0: there is no memory */
static int show_dots(PICTURE *k, int x, int y, int w, int h)
{
    int words = (w + 15) / 16, j, ox, oy;
    unsigned char *a = malloc((long)words * 2 * planes * ROWS);
    MFDB from, screen;
    if (!a)
    {
        return 0;
    }
    draw_origin(&ox, &oy);
    memset(&screen, 0, sizeof screen);
    memset(&from, 0, sizeof from);
    from.fd_addr = a;
    from.fd_w = words * 16;
    from.fd_wdwidth = words;
    from.fd_nplanes = planes;
    for (j = y; j < y + h; j += ROWS)
    {
        int rows = y + h - j < ROWS ? y + h - j : ROWS, r, i;
        short pts[8];
        for (r = 0; r < rows; r++)
        {
            unsigned long *l = (unsigned long *)(a + (long)r * words * 2 * planes);
            unsigned short *s = (unsigned short *)l;
            for (i = x; i < x + w; i++)
            {
                int d = steps_at(k, i, j + r);
                unsigned long v = d == NOT_YET ? planes == 16 ? 0xffff : 0xffffff : dots[d];
                if (planes == 16)
                {
                    *s++ = (unsigned short)v;
                }
                else
                {
                    *l++ = v;
                }
            }
        }
        from.fd_h = rows;
        pts[0] = pts[1] = 0;
        pts[2] = w - 1;
        pts[3] = rows - 1;
        pts[4] = ox + x;
        pts[5] = oy + j;
        pts[6] = ox + x + w - 1;
        pts[7] = oy + j + rows - 1;
        vro_cpyfm(app_vdi, 3, pts, &from, &screen);
    }
    free(a);
    return 1;
}

void show(PICTURE *k, int x, int y, int w, int h)
{
    int words, x0, j, ox, oy;
    unsigned short *a, *b;
    MFDB from, to, screen;
    if (x < 0)
    {
        w += x;
        x = 0;
    }
    if (y < 0)
    {
        h += y;
        y = 0;
    }
    w = x + w > k->w ? k->w - x : w;
    h = y + h > k->h ? k->h - y : h;
    if (!k->dot || !look || w <= 0 || h <= 0)
    {
        return;
    }
    if (planes > 8 || !planes)
    {
        if (!dots || !planes || !show_dots(k, x, y, w, h))
        {
            show_runs(k, x, y, w, h);
        }
        return;
    }
    x0 = x & ~15;
    words = (x + w - x0 + 15) / 16;
    a = malloc((long)words * planes * ROWS * 2);
    b = a ? malloc((long)words * planes * ROWS * 2) : NULL;
    if (!b)
    {
        free(a);
        show_runs(k, x, y, w, h);
        return;
    }
    draw_origin(&ox, &oy);
    memset(&screen, 0, sizeof screen);
    memset(&from, 0, sizeof from);
    from.fd_addr = a;
    from.fd_w = words * 16;
    from.fd_wdwidth = words;
    from.fd_stand = 1;
    from.fd_nplanes = planes;
    to = from;
    to.fd_addr = b;
    to.fd_stand = 0;
    for (j = y; j < y + h; j += ROWS)
    {
        int rows = y + h - j < ROWS ? y + h - j : ROWS, r, i, p;
        long plane = (long)words * rows;
        short pts[8];
        memset(a, 0, plane * planes * 2);
        for (r = 0; r < rows; r++)
        {
            unsigned short *line = a + (long)r * words;
            for (i = x; i < x + w; i++)
            {
                int d = steps_at(k, i, j + r);
                int c = d == NOT_YET ? 0 : look[d];
                unsigned short *q = line + ((i - x0) >> 4), bit = 0x8000 >> (i & 15);
                for (p = 0; c; p++, c >>= 1)
                {
                    if (c & 1)
                    {
                        q[p * plane] |= bit;
                    }
                }
            }
        }
        from.fd_h = to.fd_h = rows;
        vr_trnfm(app_vdi, &from, &to);
        pts[0] = x - x0;
        pts[1] = 0;
        pts[2] = x - x0 + w - 1;
        pts[3] = rows - 1;
        pts[4] = ox + x;
        pts[5] = oy + j;
        pts[6] = ox + x + w - 1;
        pts[7] = oy + j + rows - 1;
        vro_cpyfm(app_vdi, 3, pts, &to, &screen);
    }
    free(a);
    free(b);
}

/* ---- in a file: XIMG with 256 colours, whatever the screen has ---- */

static long squeeze(const unsigned char *in, int n, unsigned char *out)
{
    long o = 0;
    int i = 0, k;
    while (i < n)
    {
        for (k = i; k < n && in[k] == in[i] && k - i < 127 && (in[i] == 0 || in[i] == 255); k++)
        {
        }
        if (k > i)
        {
            out[o++] = (unsigned char)((in[i] ? 128 : 0) | (k - i));
            i = k;
            continue;
        }
        while (k < n && k - i < 255 && in[k] != 0 && in[k] != 255)
        {
            k++;
        }
        out[o++] = 128;
        out[o++] = (unsigned char)(k - i);
        memcpy(out + o, in + i, k - i);
        o += k - i;
        i = k;
    }
    return o;
}

int picture_write(const PICTURE *k, const char *path)
{
    short head[11 + 768];
    int wide = (k->w + 7) / 8, f, y, x, p, i, ok;
    unsigned char *line = malloc(wide * 8L), *out = malloc(wide * 16L + 64);
    static const short start[11] = { 1, 11 + 768, 8, 2, 265, 265, 0, 0, 0x5849, 0x4d47, 0 };
    if (!line || !out)
    {
        free(line);
        free(out);
        return 0;
    }
    memcpy(head, start, sizeof start);
    head[6] = k->w;
    head[7] = k->h;
    for (i = 0; i < 256; i++)                   /* 0 white, 1 black, then the shades */
    {
        short *rgb = &head[11 + 3 * i];
        if (i < 2)
        {
            rgb[0] = rgb[1] = rgb[2] = i ? 0 : 1000;
        }
        else
        {
            shade(i - 2 < SHADES ? i - 2 : 0, SHADES, rgb);
        }
    }
    f = (int)Fcreate(path, 0);
    ok = f >= 0 && Fwrite(f, sizeof head, head) == sizeof head;
    for (y = 0; y < k->h && ok; y++)
    {
        long n = 0;
        memset(line, 0, wide * 8L);
        for (x = 0; x < k->w; x++)
        {
            int d = steps_at(k, x, y), c = d == NOT_YET ? 0 : d >= k->most ? 1 : 2 + (int)((long)d * spread % SHADES);
            for (p = 0; c; p++, c >>= 1)
            {
                if (c & 1)
                {
                    line[p * wide + (x >> 3)] |= 128 >> (x & 7);
                }
            }
        }
        for (p = 0; p < 8; p++)
        {
            n += squeeze(line + p * wide, wide, out + n);
        }
        ok = Fwrite(f, n, out) == n;
    }
    if (f >= 0)
    {
        Fclose(f);
        if (!ok)
        {
            Fdelete(path);
        }
    }
    free(line);
    free(out);
    return ok;
}
