; FFract: how many steps a point takes. Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see LICENSE)
;
; int iter16_0(const POINT *p) and so on: with 16 bits and 32 bits for every 68000, with 32 bits for a 68020 and up, and for a 68881 or 68882.
; The digit behind the name is the kind: 0 z*z + c, 1 the same without signs (the burning ship), 2 with the sign of i turned round (the tricorn).
; The answer is how many times it went before z left the circle of radius 2, at most p->most.
;
; 16 bits: 4 before the point, 12 behind it. 32 bits: 4 and 28.

P_ZR	equ	0		; POINT, see FFRACT.H
P_ZI	equ	4
P_CR	equ	8
P_CI	equ	12
P_FZR	equ	16
P_FZI	equ	24
P_FCR	equ	32
P_FCI	equ	40
P_MOST	equ	48

	section	text

; the sign of 2 * zr * zi, which is in \2, for kind \1
turn	macro
	ifeq	\1-1
	tst.\3	\2
	bpl.s	.pos\@
	neg.\3	\2
.pos\@:
	endc
	ifeq	\1-2
	neg.\3	\2
	endc
	endm

; ---- 16 bits: three multiplications for each step ----
it16	macro
_iter16_\1:
	move.l	4(sp),a0
	movem.l	d3-d7,-(sp)
	move.l	P_ZR(a0),d0
	move.l	P_ZI(a0),d1
	move.l	P_CR(a0),d7
	move.l	P_CI(a0),a1
	move.l	P_MOST(a0),d5
	subq.w	#1,d5
	move.l	#4<<24,d6
.l\@:	move.w	d0,d2
	muls	d2,d2
	move.w	d1,d3
	muls	d3,d3
	move.l	d2,d4
	add.l	d3,d4
	cmp.l	d6,d4
	bhs.s	.out\@
	muls	d0,d1
	turn	\1,d1,l
	asl.l	#5,d1
	swap	d1
	add.w	a1,d1
	sub.l	d3,d2
	asl.l	#4,d2
	swap	d2
	add.w	d7,d2
	move.w	d2,d0
	dbra	d5,.l\@
.out\@:	move.l	P_MOST(a0),d0
	subq.l	#1,d0
	sub.w	d5,d0
	ext.l	d0
	movem.l	(sp)+,d3-d7
	rts
	endm

	it16	0
	it16	1
	it16	2

; ---- 32 bits on a 68000: d2 = d0 * d0 >> 28, d0 not negative and less than 2 in the end; d3, d4 are used. If it is 4 or more: to \2 ----
square	macro
	move.l	d0,d2
	swap	d2		; ah
	move.w	d2,d3
	mulu	d2,d2		; ah*ah
	cmp.l	#4<<24,d2
	bhs	\1
	lsl.l	#4,d2
	mulu	d0,d3		; ah*al
	move.w	d0,d4
	mulu	d4,d4		; al*al
	clr.w	d4
	swap	d4
	add.l	d3,d3		; at most 2 * 8191 * 65535: it fits
	add.l	d4,d3
	moveq	#12,d4
	lsr.l	d4,d3
	add.l	d3,d2
	endm

it32	macro
_iter32_\1:
	move.l	4(sp),a0
	movem.l	d3-d7/a2-a4,-(sp)
	move.l	P_ZR(a0),d6
	move.l	P_ZI(a0),d7
	move.l	P_CR(a0),a2
	move.l	P_CI(a0),a3
	move.l	P_MOST(a0),d5
	subq.w	#1,d5
.l\@:	move.l	d6,d0
	bpl.s	.a\@
	neg.l	d0
.a\@:	square	.out\@
	move.l	d0,a1		; |zr|
	move.l	d2,a4		; zr * zr
	move.l	d7,d0
	bpl.s	.b\@
	neg.l	d0
.b\@:	square	.out\@
	move.l	a4,d1
	add.l	d2,d1
	cmp.l	#4<<28,d1
	bhs.s	.out\@
	move.l	a4,d1
	sub.l	d2,d1
	add.l	a2,d1		; the new zr
	eor.l	d6,d7		; its sign is that of zr * zi
	move.l	d1,d6
	move.l	a1,d1		; |zr| = ah,al in d1; |zi| = bh,bl in d0
	move.l	d1,d2
	swap	d2		; ah
	move.l	d0,d3
	swap	d3		; bh
	move.w	d2,d4
	mulu	d0,d4		; ah*bl
	mulu	d3,d2		; ah*bh
	lsl.l	#5,d2
	mulu	d1,d3		; bh*al
	add.l	d3,d4		; both are less than 2^29
	mulu	d0,d1		; al*bl
	clr.w	d1
	swap	d1
	add.l	d1,d4
	moveq	#11,d1
	lsr.l	d1,d4
	add.l	d4,d2		; 2 * |zr| * |zi|
	ifne	\1-1
	tst.l	d7
	ifeq	\1
	bpl.s	.c\@
	else
	bmi.s	.c\@
	endc
	neg.l	d2
.c\@:
	endc
	add.l	a3,d2
	move.l	d2,d7
	dbra	d5,.l\@
.out\@:	move.l	P_MOST(a0),d0
	subq.l	#1,d0
	sub.w	d5,d0
	ext.l	d0
	movem.l	(sp)+,d3-d7/a2-a4
	rts
	endm

	it32	0
	it32	1
	it32	2

; ---- 32 bits on a 68020 and up, which multiplies them in one go ----
	machine	68020
it20	macro
_iter20_\1:
	move.l	4(sp),a0
	movem.l	d3-d7/a2,-(sp)
	move.l	P_ZR(a0),d0
	move.l	P_ZI(a0),d1
	move.l	P_CR(a0),a1
	move.l	P_CI(a0),a2
	move.l	P_MOST(a0),d5
	subq.w	#1,d5
.l\@:	move.l	d0,d2
	muls.l	d2,d3:d2
	move.l	d1,d4
	muls.l	d4,d6:d4
	move.l	d3,d7
	add.l	d6,d7
	cmp.l	#4<<24,d7
	bhs.s	.out\@
	lsr.l	#8,d2		; the 28 bits behind the point: the upper word moves up by 4
	lsr.l	#8,d2
	lsr.l	#8,d2
	lsr.l	#4,d2
	lsl.l	#4,d3
	or.l	d2,d3
	lsr.l	#8,d4
	lsr.l	#8,d4
	lsr.l	#8,d4
	lsr.l	#4,d4
	lsl.l	#4,d6
	or.l	d4,d6
	sub.l	d6,d3
	add.l	a1,d3		; the new zr
	muls.l	d0,d2:d1
	lsr.l	#8,d1
	lsr.l	#8,d1
	lsr.l	#8,d1
	lsr.l	#3,d1
	lsl.l	#5,d2
	or.l	d2,d1
	turn	\1,d1,l
	add.l	a2,d1
	move.l	d3,d0
	dbra	d5,.l\@
.out\@:	move.l	P_MOST(a0),d0
	subq.l	#1,d0
	sub.w	d5,d0
	ext.l	d0
	movem.l	(sp)+,d3-d7/a2
	rts
	endm

	it20	0
	it20	1
	it20	2

; ---- 68881 and 68882: 64 bits, of which a point has 53 ----
	fpu	1
itfp	macro
_iterfp_\1:
	move.l	4(sp),a0
	move.l	P_MOST(a0),d1
	subq.w	#1,d1
	fmovem.x	fp2-fp6,-(sp)
	fmove.d	P_FZR(a0),fp0
	fmove.d	P_FZI(a0),fp1
	fmove.d	P_FCR(a0),fp2
	fmove.d	P_FCI(a0),fp3
	fmove.w	#4,fp4
.l\@:	fmove.x	fp0,fp5
	fmul.x	fp0,fp5
	fmove.x	fp1,fp6
	fmul.x	fp1,fp6
	fmul.x	fp0,fp1
	fadd.x	fp1,fp1
	ifeq	\1-1
	fabs.x	fp1
	endc
	ifeq	\1-2
	fneg.x	fp1
	endc
	fmove.x	fp5,fp0
	fadd.x	fp6,fp5
	fcmp.x	fp4,fp5
	fbge	.out\@
	fsub.x	fp6,fp0
	fadd.x	fp3,fp1
	fadd.x	fp2,fp0
	dbra	d1,.l\@
.out\@:	fmovem.x	(sp)+,fp2-fp6
	move.l	P_MOST(a0),d0
	subq.l	#1,d0
	sub.w	d1,d0
	ext.l	d0
	rts
	endm

	itfp	0
	itfp	1
	itfp	2
	fpu	0
	machine	68000
