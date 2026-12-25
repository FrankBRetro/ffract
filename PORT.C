/* The port for scripts, "FFRACT".
 *   VIEW [x y width]        goes there, or tells where it is      KIND [MANDELBROT|JULIA|SHIP|TRICORN]      JULIA x y: the Julia set of this point
 *   ZOOM factor             2 is twice as close                    HOME       BACK
 *   STEPS n                 0: as many as it needs                 ENGINE [BEST|16|32|68882]: which one is wanted; without a word: which one works
 *   COLOURS RAINBOW|FIRE|OCEAN|FOREST|GREY
 *   WAIT                    answers when the picture is done: how many 200ths of a second it took       STATE: per cent       STOP
 *   PICTURE path            writes it as .IMG                      OPEN path       SAVE path: the place
 * Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see LICENSE) */
#include "FFRACT.H"
#include <strex.h>

static int which(const char *s, const char *words)
{
    int n = 0, k;
    for (; *words; words += k, words += *words == ' ', n++)
    {
        k = strcspn(words, " ");
        if (strlen(s) == k && !strnicmp(s, words, k))
        {
            return n;
        }
    }
    return -1;
}

static int numbers(char *s, double *v)
{
    int n = 0;
    char *e;
    while (n < 3 && *(s += strspn(s, " ")))
    {
        v[n++] = strtod(s, &e);
        if (e == s)
        {
            return 0;
        }
        s = e;
    }
    return *s ? 0 : n;
}

static long command(char *cmd, char *arg)
{
    char b[100];
    double v[3];
    int n;
    switch (which(cmd, "VIEW KIND JULIA ZOOM HOME BACK STEPS ENGINE COLOURS WAIT STATE STOP PICTURE OPEN SAVE"))
    {
        case 0:
            if (!*arg)
            {
                sprintf(b, "%.17g %.17g %.17g", view.x, view.y, view.w);
                strex_result(b);
                return STREX_OK;
            }
            if (numbers(arg, v) != 3 || v[2] < 1e-14 || v[2] > 16)
            {
                return strex_fail("x, y and a width up to 16 are expected.");
            }
            remember();
            view.x = v[0];
            view.y = v[1];
            view.w = v[2];
            again();
            return STREX_OK;
        case 1:
            if (!*arg)
            {
                strex_result(kind_names[view.kind]);
                return STREX_OK;
            }
            n = which(arg, "MANDELBROT JULIA SHIP TRICORN");
            if (n < 0)
            {
                return strex_fail("There is no such kind.");
            }
            remember();
            whole(n);
            again();
            return STREX_OK;
        case 2:
            if (numbers(arg, v) != 2)
            {
                return strex_fail("x and y are expected.");
            }
            remember();
            whole(JULIA);
            view.jx = v[0];
            view.jy = v[1];
            again();
            return STREX_OK;
        case 3:
            if (numbers(arg, v) != 1 || v[0] <= 0)
            {
                return strex_fail("A number is expected.");
            }
            zoom(view.x, view.y, 1 / v[0]);
            return STREX_OK;
        case 4:
            m_all(NULL, NULL);
            return STREX_OK;
        case 5:
            m_back(NULL, NULL);
            return STREX_OK;
        case 6:
            view.most = atol(arg);
            view.most = view.most < 0 || view.most > 30000 ? 0 : view.most;
            again();
            return STREX_OK;
        case 7:
            if (!*arg)
            {
                strex_result(engine_names[work.engine]);
                return STREX_OK;
            }
            n = which(arg, "BEST 16 32 68882");
            if (n < 0 || (n == E_FPU && !has_fpu()))
            {
                return strex_fail(n < 0 ? "BEST, 16, 32 or 68882 is expected." : "There is no 68882 here.");
            }
            engine = n;
            again();
            return STREX_OK;
        case 8:
            n = which(arg, "RAINBOW FIRE OCEAN FOREST GREY");
            if (n < 0)
            {
                return strex_fail("There are no such colours.");
            }
            palette = n;
            colours_make();
            ctl_redraw(&main_picture);
            return STREX_OK;
        case 9:
        {
            void *h;
            if (work.done >= work.all)
            {
                sprintf(b, "%ld", work.ticks);
                strex_result(b);
                return STREX_OK;
            }
            h = strex_hold();
            when_done(h);
            return STREX_HELD;
        }
        case 10:
            sprintf(b, "%ld", work.all ? (long)((double)work.done * 100 / work.all) : 0L);
            strex_result(b);
            return STREX_OK;
        case 11:
            frm_main.keycode = 27;
            on_main_key(&frm_main, NULL);
            return STREX_OK;
        case 12:
            return work.dot && picture_write(&work, arg) ? STREX_OK : strex_fail("The file can't be written.");
        case 13:
            return place_load(arg) ? STREX_OK : strex_fail("This is no place of FFract, or it can't be read.");
        case 14:
            return place_save(arg) ? STREX_OK : strex_fail("The file can't be written.");
    }
    return STREX_UNKNOWN;
}

void port_open(void)
{
    strex_open("FFRACT", command);
}
