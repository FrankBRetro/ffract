/* FFract: the window, and the work in the background.
 * Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see LICENSE) */
#include "FFRACT.H"
#include <strex.h>

PICTURE work;
enum { MOST_BACK = 20, SLICE = 20 };            /* a tenth of a second at a time */
static VIEW back[MOST_BACK];
static int nback, picking, stopped;
static void *held;
static WORK task;                               /* it is a thread that calculates, where there are any: see work.h */
static int once_more;                           /* the thread is to stop, and to begin with another view */
static double tall;                             /* how much higher than wide a dot is */

/* ---- working ---- */

static void title(void)
{
    char b[80], t[30] = "";
    long s = work.ticks / 20;
    const char *e = engine_names[work.engine];
    if (!work.dot)
    {
        strcpy(b, "FFract: not enough memory");
    }
    else if (picking)
    {
        strcpy(b, "FFract: click on a point");
    }
    else if (work.done < work.all && !stopped)
    {
        sprintf(b, "%s, %s, %ld%%", kind_names[view.kind], e, (long)((double)work.done * 100 / work.all));
    }
    else
    {
        sprintf(t, ", %ld.%ld s", s / 10, s % 10);
        sprintf(b, "%s, %s%s%s", kind_names[view.kind], e, stopped ? ", stopped" : t, work.deep ? " - too deep" : "");
    }
    if (strcmp(frm_main.title ? frm_main.title : "", b))
    {
        form_title(&frm_main, b);
    }
}

/* the part of the window that has changed is drawn again */
static void redraw_part(void)
{
    GRECT r;
    short m[8];
    int x0, y0, x1, y1;
    thr_lock(&part_lock);
    x0 = work.px0;
    y0 = work.py0;
    x1 = work.px1;
    y1 = work.py1;
    if (frm_main.win)
    {
        work.px1 = work.px0 - 1;
    }
    thr_unlock(&part_lock);
    if (x1 < x0 || !frm_main.win)
    {
        return;
    }
    show_changed(x0, y0, x1, y1);
    ctl_rect(&main_picture, &r);
    m[0] = WM_REDRAW;
    m[1] = m[2] = 0;
    m[3] = frm_main.win;
    m[4] = r.x + x0;
    m[5] = r.y + y0;
    m[6] = x1 - x0 + 1;
    m[7] = y1 - y0 + 1;
    _form_message(m);
}

static void answer(int ok)
{
    char b[30];
    if (held)
    {
        void *h = held;
        held = NULL;
        sprintf(b, "%ld", work.ticks);
        if (!ok)
        {
            strex_fail("It was stopped.");
        }
        strex_answer(h, ok ? STREX_OK : STREX_FAILED, b);
    }
}

static void ended(void)
{
    toolbar_enable(&main_bar, 8, 0);
    title();
    answer(1);
}

/* ---- with threads ---- */

static void begin(void);

static int go_on(void)                          /* asked by all that calculate */
{
    return work_report(&task, 0);
}

static long calculate(WORK *w)
{
    if (work_processors() > 1)
    {
        work_together(&work, go_on);
        return !w->stop;
    }
    while (work_on(&work, SLICE))
    {
        if (!work_report(w, 0))
        {
            return 0;
        }
    }
    return 1;
}

static void progress(WORK *w)
{
    (void)w;
    redraw_part();
    title();
}

static void calculated(WORK *w)
{
    if (once_more)
    {
        once_more = 0;
        begin();                                /* a script that waits, waits for this one */
        return;
    }
    redraw_part();
    if (w->value)
    {
        ended();
    }
}

/* ---- and without: a slice now and then. Work that waits for work_start would pile up when the user goes on ---- */

static void on_time(FORM *f, CONTROL *c)
{
    static int n;
    int more = work_on(&work, SLICE);
    (void)f;
    (void)c;
    redraw_part();
    if (!more)
    {
        app_every(0, NULL);
        ended();
    }
    else if (!(++n & 7))
    {
        title();
    }
}

void when_done(void *h)
{
    held = h;
    if (!once_more && work.done >= work.all)
    {
        answer(1);
    }
}

static void begin(void)
{
    GRECT r;
    int ok;
    if (!frm_main.win)
    {
        return;
    }
    ctl_rect(&main_picture, &r);
    if (r.w < 8 || r.h < 8)
    {
        return;
    }
    stopped = 0;
    if (task.running)                           /* its memory is needed until it has stopped */
    {
        once_more = 1;
        work_stop(&task);
        return;
    }
    colours_make();
    ok = work_begin(&work, &view, r.w, r.h, tall);
    checks();
    toolbar_enable(&main_bar, 8, ok);
    toolbar_enable(&main_bar, 3, nback > 0);
    title();
    ctl_redraw(&main_picture);
    if (ok && thr_there() && !_debugged)
    {
        work_parallel = work_processors() > 1;
        work_start(&task, calculate, progress, calculated, NULL);
    }
    else if (ok)
    {
        app_every(10, on_time);
    }
}

void again(void)
{
    answer(0);
    begin();
}

void checks(void)
{
    menu_check(&menu_m_mandelbrot, view.kind == MANDELBROT);
    menu_check(&menu_m_julia, view.kind == JULIA);
    menu_check(&menu_m_ship, view.kind == SHIP);
    menu_check(&menu_m_tricorn, view.kind == TRICORN);
    menu_enable(&menu_m_back, nback > 0);
}

void on_picture_draw(FORM *f, CONTROL *c)
{
    int x, y, w, h;
    (void)f;
    (void)c;
    if (work.dot)
    {
        draw_area(&x, &y, &w, &h);
        show(&work, x, y, w, h);
    }
}

void on_main_resize(FORM *f, CONTROL *c)
{
    GRECT r;
    (void)f;
    (void)c;
    ctl_rect(&main_picture, &r);
    if (r.w != work.w || r.h != work.h)
    {
        again();
    }
}

/* our own colours only while the window is in front: other programs want theirs back */
void on_main_front(FORM *f, CONTROL *c)
{
    (void)c;
    if (app_colours < 256)
    {
        colours_set(f->in_front && own_pens);
    }
}

/* ---- moving about ---- */

void remember(void)
{
    if (nback == MOST_BACK)
    {
        memmove(back, back + 1, --nback * sizeof *back);
    }
    back[nback++] = view;
}

void zoom(double x, double y, double factor)
{
    remember();
    view.x = x;
    view.y = y;
    view.w *= factor;
    view.w = view.w > 16 ? 16 : view.w < 1e-14 ? 1e-14 : view.w;
    again();
}

static double x_of(double i)
{
    return view.x + (i - work.w / 2) * (view.w / work.w);
}

static double y_of(double j)
{
    return view.y - (j - work.h / 2) * (view.w / work.w) * tall;
}

void on_picture_click(FORM *f, CONTROL *c)
{
    int x = (int)f->x, y = (int)f->y;
    short w, h;
    GRECT r;
    if (!work.dot)
    {
        return;
    }
    if (picking)
    {
        double jx = x_of(x), jy = y_of(y);
        picking = 0;
        remember();
        whole(JULIA);
        view.jx = jx;
        view.jy = jy;
        again();
        return;
    }
    if (f->clicks > 1)
    {
        zoom(x_of(x), y_of(y), _form_shift & 3 ? 2 : 0.5);
        return;
    }
    ctl_rect(c, &r);
    wind_update(BEG_MCTRL);
    graf_rubberbox(r.x + x, r.y + y, 1, 1, &w, &h);
    wind_update(END_MCTRL);
    w = x + w > work.w ? work.w - x : w;
    h = y + h > work.h ? work.h - y : h;
    if (w > 7 && h > 7)                         /* all of the box can be seen */
    {
        double a = (double)w / work.w, b = (double)h / work.h;
        zoom(x_of(x + w / 2.0), y_of(y + h / 2.0), a > b ? a : b);
    }
}

void on_main_key(FORM *f, CONTROL *c)
{
    int scan = f->keycode >> 8 & 255, k = f->keycode & 255;
    double by = view.w / 4, x = view.x, y = view.y;
    (void)c;
    if (scan == 0x48 || scan == 0x50 || scan == 0x4b || scan == 0x4d)
    {
        y += scan == 0x48 ? by : scan == 0x50 ? -by : 0;
        x += scan == 0x4d ? by : scan == 0x4b ? -by : 0;
        zoom(x, y, 1);
    }
    else if (k == '+' || k == '-')
    {
        zoom(x, y, k == '+' ? 0.5 : 2);
    }
    else if (k == 27)
    {
        picking = 0;
        app_every(0, NULL);
        once_more = 0;
        work_stop(&task);
        stopped = work.done < work.all;
        answer(0);
        title();
    }
    else
    {
        return;
    }
    f->keycode = 0;
}

/* ---- buttons and menus ---- */

void on_bar(FORM *f, CONTROL *c)
{
    static const HANDLER does[] = { m_all, m_closer, m_farther, m_back, NULL, NULL, m_options, m_picture };
    int i = (int)ctl_value(c);
    if (i == 5 && toolbar_choice(c) >= 0)
    {
        palette = toolbar_choice(c);
        colours_make();
        settings_save();
        ctl_redraw(&main_picture);
    }
    else if (i == 8)
    {
        f->keycode = 27;
        on_main_key(f, c);
    }
    else if (i >= 0 && i < 8 && does[i])
    {
        does[i](f, c);
    }
}

/* all of it, also in a window that is wide and low */
void whole(int k)
{
    GRECT r;
    double high = k == JULIA ? 2.6 : k == TRICORN ? 3.6 : 2.6;
    view_all(&view, k);
    ctl_rect(&main_picture, &r);
    if (r.h > 8 && view.w * r.h * tall / r.w < high)
    {
        view.w = high * r.w / (r.h * tall);
    }
}

static void kind(int k)
{
    remember();
    if (k == JULIA && !view.jx && !view.jy)
    {
        view.jx = -0.8;
        view.jy = 0.156;
    }
    whole(k);
    again();
}

void m_mandelbrot(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    kind(MANDELBROT);
}

void m_julia(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    kind(JULIA);
}

void m_ship(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    kind(SHIP);
}

void m_tricorn(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    kind(TRICORN);
}

void m_point(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    if (view.kind != MANDELBROT)
    {
        kind(MANDELBROT);
    }
    picking = 1;
    title();
}

void m_all(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    remember();
    whole(view.kind);
    again();
}

void m_closer(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    zoom(view.x, view.y, 0.5);
}

void m_farther(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    zoom(view.x, view.y, 2);
}

void m_back(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    if (nback)
    {
        view = back[--nback];
        again();
    }
}

static void put_number(CONTROL *c, double v)
{
    char b[40];
    sprintf(b, "%.16g", v);
    b[22] = 0;
    ctl_set_text(c, b);
}

void m_options(FORM *f, CONTROL *c)
{
    char b[60];
    VIEW was = view;
    int e = engine, q = quick;
    (void)f;
    (void)c;
    ctl_set(&options_kind, view.kind);
    sprintf(b, "%ld", view.most);
    ctl_set_text(&options_most, b);
    put_number(&options_x, view.x);
    put_number(&options_y, view.y);
    put_number(&options_width, view.w);
    put_number(&options_jx, view.jx);
    put_number(&options_jy, view.jy);
    ctl_set(&options_engine, engine);
    ctl_set(&options_quick, quick);
    ctl_set(&options_own, own_pens);
    ctl_enable(&options_own, app_colours == 16);
    ctl_set(&options_spread, spread);
    ctl_enable(&options_spread, app_colours >= 256);
    ctl_set_text(&options_info, has_fpu() ? "There is a 68881 or 68882." : "There is no 68882 here.");
    if (!form_modal(&frm_options))
    {
        return;
    }
    view.kind = (short)ctl_value(&options_kind);
    view.most = atol(ctl_text(&options_most));
    view.most = view.most < 0 ? 0 : view.most > 30000 ? 30000 : view.most;
    view.x = strtod(ctl_text(&options_x), NULL);
    view.y = strtod(ctl_text(&options_y), NULL);
    view.w = strtod(ctl_text(&options_width), NULL);
    view.w = view.w < 1e-14 ? was.w : view.w > 16 ? 16 : view.w;
    view.jx = strtod(ctl_text(&options_jx), NULL);
    view.jy = strtod(ctl_text(&options_jy), NULL);
    engine = (short)ctl_value(&options_engine);
    quick = (short)ctl_value(&options_quick);
    spread = (short)ctl_value(&options_spread);
    if (own_pens != ctl_value(&options_own))
    {
        colours_set(0);
        own_pens = (short)ctl_value(&options_own);
        colours_set(own_pens);
    }
    settings_save();
    if (view.kind != was.kind && view.x == was.x && view.y == was.y && view.w == was.w)
    {
        whole(view.kind);
    }
    if (memcmp(&was, &view, sizeof was) || e != engine || q != quick)
    {
        VIEW now = view;
        view = was;
        remember();
        view = now;
        again();
    }
    else
    {
        colours_make();
        ctl_redraw(&main_picture);
    }
}

/* ---- files ---- */

int place_save(const char *path)
{
    char b[300];
    int n = sprintf(b, "FFRACT 1\r\nkind %s\r\nx %.17g\r\ny %.17g\r\nwidth %.17g\r\n", kind_names[view.kind], view.x, view.y, view.w);
    n += sprintf(b + n, "jx %.17g\r\njy %.17g\r\nsteps %ld\r\ncolours %d\r\nspread %d\r\n", view.jx, view.jy, view.most, palette, spread);
    return file_write(path, b, n);
}

int place_load(const char *path)
{
    char *t = file_read(path, NULL), *l, *next;
    VIEW v = view;
    int i;
    if (!t || strncmp(t, "FFRACT", 6))
    {
        free(t);
        return 0;
    }
    for (l = t; *l; l = next)
    {
        char *a;
        next = l + strcspn(l, "\r\n");
        while (*next == '\r' || *next == '\n')
        {
            *next++ = 0;
        }
        a = l + strcspn(l, " ");
        if (*a)
        {
            *a++ = 0;
        }
        for (i = 0; !strcmp(l, "kind") && i < KINDS; i++)
        {
            v.kind = stricmp(a, kind_names[i]) ? v.kind : i;
        }
        v.x = strcmp(l, "x") ? v.x : strtod(a, NULL);
        v.y = strcmp(l, "y") ? v.y : strtod(a, NULL);
        v.w = strcmp(l, "width") ? v.w : strtod(a, NULL);
        v.jx = strcmp(l, "jx") ? v.jx : strtod(a, NULL);
        v.jy = strcmp(l, "jy") ? v.jy : strtod(a, NULL);
        v.most = strcmp(l, "steps") ? v.most : atol(a);
        palette = strcmp(l, "colours") ? palette : atoi(a);
        spread = strcmp(l, "spread") ? spread : atoi(a);
    }
    free(t);
    palette = palette < 0 || palette >= PALETTES ? 0 : palette;
    spread = spread < 1 || spread > 20 ? 6 : spread;
    v.most = v.most < 0 || v.most > 30000 ? 0 : v.most;
    v.w = v.w < 1e-14 || v.w > 16 ? 4 : v.w;
    remember();
    view = v;
    again();
    return 1;
}

void m_open(FORM *f, CONTROL *c)
{
    static char p[140];
    (void)f;
    (void)c;
    if (file_pick(p, "Open a place", "*.FFR") && *file_name(p) && !place_load(p))
    {
        app_say("This is no place of FFract, or it can't be read.");
    }
}

static int may(const char *p)
{
    return *file_name(p) && (!file_exists(p) || app_yes("This file is there already. Replace it?"));
}

void m_save(FORM *f, CONTROL *c)
{
    static char p[140] = "PLACE.FFR";
    (void)f;
    (void)c;
    if (file_pick(p, "Save the place", "*.FFR") && may(p))
    {
        if (!place_save(p))
        {
            app_say("The file can't be written.");
        }
        share_changed(p);
    }
}

void m_picture(FORM *f, CONTROL *c)
{
    static char p[140] = "FRACTAL.IMG";
    (void)f;
    (void)c;
    if (work.dot && file_pick(p, "Save the picture", "*.IMG") && may(p))
    {
        if (!picture_write(&work, p))
        {
            app_say("The file can't be written.");
        }
        share_changed(p);
    }
}

void m_copy(FORM *f, CONTROL *c)
{
    char p[150];
    (void)f;
    (void)c;
    if (!work.dot || !clip_clear() || !picture_write(&work, clip_path("IMG", p)))
    {
        app_say("The clipboard can't be written.");
    }
}

static void given(const char *path)
{
    if (!place_load(path))
    {
        app_say("This is no place of FFract, or it can't be read.");
    }
}

void on_drop(FORM *f, CONTROL *c)
{
    char p[140];
    (void)f;
    (void)c;
    if (*drop_kind() != '.')
    {
        sprintf(p, "%.*s", (int)strcspn(drop_text(), "\n") > 139 ? 139 : (int)strcspn(drop_text(), "\n"), drop_text());
        given(p);
    }
}

void settings_save(void)
{
    set_setting_number("palette", palette);
    set_setting_number("spread", spread);
    set_setting_number("engine", engine);
    set_setting_number("quick", quick);
    set_setting_number("own", own_pens);
}

void m_quit(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    app_quit();
}

void on_main_close(FORM *f, CONTROL *c)
{
    m_quit(f, c);
}

static void last(void)
{
    if (app_vdi)
    {
        colours_set(0);
    }
}

void start(void)
{
    GRECT r;
    palette = (short)setting_number("palette", 0);
    palette = palette < 0 || palette >= PALETTES ? 0 : palette;
    spread = (short)setting_number("spread", 6);
    engine = (short)setting_number("engine", E_BEST);
    quick = (short)setting_number("quick", 1);
    own_pens = (short)setting_number("own", 1);
    wind_rect(0, WF_WORKXYWH, &r);
    tall = r.w > 2 * (r.h + 40) ? 2 : 1;        /* ST medium */
    hook_end = last;
    view_all(&view, MANDELBROT);
    if (!setting_text("window main", NULL))
    {
        form_place(&frm_main, r.x, r.y, r.w > 400 ? 400 : r.w, r.h > 340 ? 340 : r.h);
    }
    colours_make();
    colours_set(app_colours >= 256 || own_pens);
    form_show(&frm_main);
    whole(MANDELBROT);
    again();
    share_files(given);
    port_open();
}
