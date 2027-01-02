/* FFract, fractals for the Atari, with whole numbers or a 68882. Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see LICENSE) */
#ifndef FFRACT_H
#define FFRACT_H
#include "FORMS.H"
#include <formlow.h>
#include <drag.h>
#include <draw.h>
#include <easy.h>
#include <folder.h>
#include <math.h>
#include <share.h>
#include <theme.h>
#include <toolbar.h>
#include <work.h>
#include <sprthrd.h>
#include <tos.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- FRACT.C: the numbers. It draws nothing ---- */
typedef struct POINT                            /* what ITER.S wants to know. The offsets are written there too */
{
    long zr, zi, cr, ci;                        /* 4 or 28 bits behind the point... */
    double fzr, fzi, fcr, fci;                  /* ...or for the 68882 */
    long most;
} POINT;
enum { MANDELBROT, JULIA, SHIP, TRICORN, KINDS };
enum { E_BEST, E_16, E_32, E_FPU };
typedef struct VIEW
{
    short kind;
    double x, y, w;                             /* the middle, and how wide it is */
    double jx, jy;                              /* the number that a Julia set belongs to */
    long most;                                  /* steps; 0: as many as it seems to need */
} VIEW;
typedef struct FPICTURE                            /* a picture, and how far it is */
{
    unsigned short *dot;                        /* steps for each; NOT_YET */
    short w, h;
    long most, done, all, ticks;                /* ticks: 200 for each second that was worked */
    short engine, fast, deep;                   /* which one; fast: a 68020 or up; deep: the numbers are too small for it */
    VIEW v;
    double *xs, *ys;
    long *lx, *ly;
    int (*iter)(const POINT *);                 /* the engine's own routine */
    POINT start;                                /* what is the same for all dots */
    short coarse, tile_x, tile_y;
    short px0, py0, px1, py1;                   /* what has changed since somebody looked; px1 < px0: nothing */
} FPICTURE;
#define PICTURE FPICTURE                        /* the library has another one */
enum { NOT_YET = 0xffff };
extern VIEW view;
extern thr_mutex part_lock;                     /* for px0 to py1: one thread calculates, another one draws */
extern short engine, quick;                     /* what the user wants; quick: a box whose edge is all the same is filled */
extern const char *const kind_names[KINDS], *const engine_names[4];
int  has_fpu(void);
int  work_begin(PICTURE *k, const VIEW *v, int w, int h, double tall);           /* tall: how much higher than wide a dot is. 0: no memory */
void work_together(PICTURE *k, int (*go_on)(void));     /* all of it on several processors at once. go_on returns 0 when it is to stop */
int  work_on(PICTURE *k, long ticks);              /* for so long. 0: it is finished */
void work_end(PICTURE *k);
void view_all(VIEW *v, int kind);
long steps_for(const VIEW *v);
long ticks_now(void);

/* ---- SHOW.C: the colours, and the picture on the screen and in files ---- */
enum { PALETTES = 5 };
extern short palette, spread, own_pens;
void colours_make(void);                        /* after another choice, or steps */
void colours_set(int on);                       /* our own ones, or the ones that were there before */
void show_changed(int x0, int y0, int x1, int y1); /* these dots are others now: the next show makes them again */
void show(PICTURE *k, int x, int y, int w, int h); /* in a Draw routine */
int  picture_write(const PICTURE *k, const char *path);

/* ---- MAIN.C ---- */
extern PICTURE work;
void again(void);                               /* from the beginning, after the view has changed */
void whole(int kind);                           /* shows all of this kind */
void remember(void);                            /* for Back, before it changes */
void zoom(double x, double y, double factor);
int  place_load(const char *path);
int  place_save(const char *path);
void settings_save(void);
void when_done(void *held);                     /* a script waits */
void checks(void);

void port_open(void);
#endif
