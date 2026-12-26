/*
 * asmreg.h - pin a function parameter to an m68k register.
 *
 * The assembly routines in this library read their arguments from fixed
 * registers (a0/a1/a2 for pointers, d0/d1 for lengths). Annotating the
 * declarations makes that explicit, so the calls are correct whether or not
 * the program is built with -mregparm=3.
 */
#ifndef __ASMREG_H__
#define __ASMREG_H__

/*
 * The 32-bit field asm uses mulu.l with a 64-bit result.  Every 680x0 from
 * the 68020 on has it -- including the 68030, 68040 and the Apollo 68080 --
 * except the 68060, which dropped it.  The CPU macros do not imply each
 * other (e.g. -m68040 defines only __mc68040__), so test them all.
 */
#if (defined(__mc68020__) || defined(__mc68030__) || defined(__mc68040__) \
     || defined(__mc68080__)) && !defined(__mc68060__)
#define ED_HAS_MULU64 1
#endif

#ifdef __mc68000__
#define __REG(x) __asm(#x)
#else
#define __REG(x)
#endif

#endif
