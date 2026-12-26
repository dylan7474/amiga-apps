# ----------------------------------------------------------------------
# addmodmul16-poly-comba.asm - fused Poly1305 update and standalone reduction
#
# License:
#   This file is licensed under the GNU General Public License v3.0 (GPL-3.0).
#   You may redistribute and/or modify it under the terms of the GPL as
#   published by the Free Software Foundation, either version 3 of the License,
#   or (at your option) any later version.
#
#   This file is distributed in the hope that it will be useful,
#   but WITHOUT ANY WARRANTY; without even the implied warranty of
#   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
#   GNU General Public License for more details.
#
#   You should have received a copy of the GNU General Public License
#   along with this program. If not, see <https://www.gnu.org/licenses/>.
#
# Author:
#   Stefan "Bebbo" Franke <stefan@franke.ms>
#
# Contents:
#   _addmodmul16: (A+N)*R mod (2^130-5), native word Comba
#   _mod5: original standalone reduction, unchanged
#   Preconditions: A+N < 2^144, R < 2^128 (Poly1305 operands).
# ----------------------------------------------------------------------

.globl _addmodmul16
_addmodmul16:
    movem.l d2-d7/a2-a4,-(sp)
    lea     -20(sp),sp
    move.l  a0,a3
    move.l  (a3)+,d0
    move.l  (a1)+,d1
    add.l   d1,d0
    move.l  d0,0(sp)
    move.l  (a3)+,d0
    move.l  (a1)+,d1
    addx.l  d1,d0
    move.l  d0,4(sp)
    move.l  (a3)+,d0
    move.l  (a1)+,d1
    addx.l  d1,d0
    move.l  d0,8(sp)
    move.l  (a3)+,d0
    move.l  (a1)+,d1
    addx.l  d1,d0
    move.l  d0,12(sp)
    move.l  (a3)+,d0
    move.l  (a1)+,d1
    addx.l  d1,d0
    move.l  d0,16(sp)
    moveq   #0,d0
    moveq   #0,d1
    moveq   #0,d7
    moveq   #0,d5
    moveq   #0,d6

    | Column 0
    move.w  2(sp),d2
    mulu.w  2(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  d0,2(a0)
    move.w  d1,d0
    swap    d0
    moveq   #0,d1

    | Column 1
    move.w  2(sp),d2
    mulu.w  0(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  0(sp),d2
    mulu.w  2(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  d0,0(a0)
    move.w  d1,d0
    swap    d0
    moveq   #0,d1

    | Column 2
    move.w  2(sp),d2
    mulu.w  6(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  0(sp),d2
    mulu.w  0(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  6(sp),d2
    mulu.w  2(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  d0,6(a0)
    move.w  d1,d0
    swap    d0
    moveq   #0,d1

    | Column 3
    move.w  2(sp),d2
    mulu.w  4(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  0(sp),d2
    mulu.w  6(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  6(sp),d2
    mulu.w  0(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  4(sp),d2
    mulu.w  2(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  d0,4(a0)
    move.w  d1,d0
    swap    d0
    moveq   #0,d1

    | Column 4
    move.w  2(sp),d2
    mulu.w  10(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  0(sp),d2
    mulu.w  4(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  6(sp),d2
    mulu.w  6(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  4(sp),d2
    mulu.w  0(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  10(sp),d2
    mulu.w  2(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  d0,10(a0)
    move.w  d1,d0
    swap    d0
    moveq   #0,d1

    | Column 5
    move.w  2(sp),d2
    mulu.w  8(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  0(sp),d2
    mulu.w  10(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  6(sp),d2
    mulu.w  4(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  4(sp),d2
    mulu.w  6(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  10(sp),d2
    mulu.w  0(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  8(sp),d2
    mulu.w  2(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  d0,8(a0)
    move.w  d1,d0
    swap    d0
    moveq   #0,d1

    | Column 6
    move.w  2(sp),d2
    mulu.w  14(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  0(sp),d2
    mulu.w  8(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  6(sp),d2
    mulu.w  10(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  4(sp),d2
    mulu.w  4(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  10(sp),d2
    mulu.w  6(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  8(sp),d2
    mulu.w  0(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  14(sp),d2
    mulu.w  2(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  d0,14(a0)
    move.w  d1,d0
    swap    d0
    moveq   #0,d1

    | Column 7
    move.w  2(sp),d2
    mulu.w  12(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  0(sp),d2
    mulu.w  14(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  6(sp),d2
    mulu.w  8(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  4(sp),d2
    mulu.w  10(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  10(sp),d2
    mulu.w  4(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  8(sp),d2
    mulu.w  6(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  14(sp),d2
    mulu.w  0(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  12(sp),d2
    mulu.w  2(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  d0,12(a0)
    move.w  d1,d0
    swap    d0
    moveq   #0,d1

    | Column 8
    move.w  0(sp),d2
    mulu.w  12(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  6(sp),d2
    mulu.w  14(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  4(sp),d2
    mulu.w  8(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  10(sp),d2
    mulu.w  10(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  8(sp),d2
    mulu.w  4(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  14(sp),d2
    mulu.w  6(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  12(sp),d2
    mulu.w  0(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  18(sp),d2
    mulu.w  2(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  d0,d6
    moveq   #3,d3
    and.l   d6,d3
    move.l  d3,16(a0)
    move.w  d1,d0
    swap    d0
    moveq   #0,d1

    | Column 9
    move.w  6(sp),d2
    mulu.w  12(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  4(sp),d2
    mulu.w  14(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  10(sp),d2
    mulu.w  8(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  8(sp),d2
    mulu.w  10(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  14(sp),d2
    mulu.w  4(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  12(sp),d2
    mulu.w  6(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  18(sp),d2
    mulu.w  0(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    moveq   #0,d3
    move.w  d6,d3
    lsr.w   #2,d3
    move.w  d0,d6
    move.w  d0,d4
    ror.w   #2,d4
    and.w   #0xc000,d4
    or.w    d4,d3
    move.l  d3,d4
    add.l   d3,d3
    add.l   d3,d3
    add.l   d4,d3
    add.l   d5,d3
    moveq   #0,d4
    move.w  2(a0),d4
    add.l   d4,d3
    move.w  d3,2(a0)
    swap    d3
    moveq   #0,d5
    move.w  d3,d5
    move.w  d1,d0
    swap    d0
    moveq   #0,d1

    | Column 10
    move.w  4(sp),d2
    mulu.w  12(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  10(sp),d2
    mulu.w  14(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  8(sp),d2
    mulu.w  8(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  14(sp),d2
    mulu.w  10(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  12(sp),d2
    mulu.w  4(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  18(sp),d2
    mulu.w  6(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    moveq   #0,d3
    move.w  d6,d3
    lsr.w   #2,d3
    move.w  d0,d6
    move.w  d0,d4
    ror.w   #2,d4
    and.w   #0xc000,d4
    or.w    d4,d3
    move.l  d3,d4
    add.l   d3,d3
    add.l   d3,d3
    add.l   d4,d3
    add.l   d5,d3
    moveq   #0,d4
    move.w  0(a0),d4
    add.l   d4,d3
    move.w  d3,0(a0)
    swap    d3
    moveq   #0,d5
    move.w  d3,d5
    move.w  d1,d0
    swap    d0
    moveq   #0,d1

    | Column 11
    move.w  10(sp),d2
    mulu.w  12(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  8(sp),d2
    mulu.w  14(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  14(sp),d2
    mulu.w  8(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  12(sp),d2
    mulu.w  10(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  18(sp),d2
    mulu.w  4(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    moveq   #0,d3
    move.w  d6,d3
    lsr.w   #2,d3
    move.w  d0,d6
    move.w  d0,d4
    ror.w   #2,d4
    and.w   #0xc000,d4
    or.w    d4,d3
    move.l  d3,d4
    add.l   d3,d3
    add.l   d3,d3
    add.l   d4,d3
    add.l   d5,d3
    moveq   #0,d4
    move.w  6(a0),d4
    add.l   d4,d3
    move.w  d3,6(a0)
    swap    d3
    moveq   #0,d5
    move.w  d3,d5
    move.w  d1,d0
    swap    d0
    moveq   #0,d1

    | Column 12
    move.w  8(sp),d2
    mulu.w  12(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  14(sp),d2
    mulu.w  14(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  12(sp),d2
    mulu.w  8(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  18(sp),d2
    mulu.w  10(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    moveq   #0,d3
    move.w  d6,d3
    lsr.w   #2,d3
    move.w  d0,d6
    move.w  d0,d4
    ror.w   #2,d4
    and.w   #0xc000,d4
    or.w    d4,d3
    move.l  d3,d4
    add.l   d3,d3
    add.l   d3,d3
    add.l   d4,d3
    add.l   d5,d3
    moveq   #0,d4
    move.w  4(a0),d4
    add.l   d4,d3
    move.w  d3,4(a0)
    swap    d3
    moveq   #0,d5
    move.w  d3,d5
    move.w  d1,d0
    swap    d0
    moveq   #0,d1

    | Column 13
    move.w  14(sp),d2
    mulu.w  12(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  12(sp),d2
    mulu.w  14(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  18(sp),d2
    mulu.w  8(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    moveq   #0,d3
    move.w  d6,d3
    lsr.w   #2,d3
    move.w  d0,d6
    move.w  d0,d4
    ror.w   #2,d4
    and.w   #0xc000,d4
    or.w    d4,d3
    move.l  d3,d4
    add.l   d3,d3
    add.l   d3,d3
    add.l   d4,d3
    add.l   d5,d3
    moveq   #0,d4
    move.w  10(a0),d4
    add.l   d4,d3
    move.w  d3,10(a0)
    swap    d3
    moveq   #0,d5
    move.w  d3,d5
    move.w  d1,d0
    swap    d0
    moveq   #0,d1

    | Column 14
    move.w  12(sp),d2
    mulu.w  12(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    move.w  18(sp),d2
    mulu.w  14(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    moveq   #0,d3
    move.w  d6,d3
    lsr.w   #2,d3
    move.w  d0,d6
    move.w  d0,d4
    ror.w   #2,d4
    and.w   #0xc000,d4
    or.w    d4,d3
    move.l  d3,d4
    add.l   d3,d3
    add.l   d3,d3
    add.l   d4,d3
    add.l   d5,d3
    moveq   #0,d4
    move.w  8(a0),d4
    add.l   d4,d3
    move.w  d3,8(a0)
    swap    d3
    moveq   #0,d5
    move.w  d3,d5
    move.w  d1,d0
    swap    d0
    moveq   #0,d1

    | Column 15
    move.w  18(sp),d2
    mulu.w  12(a2),d2
    add.l   d2,d0
    addx.l  d7,d1
    moveq   #0,d3
    move.w  d6,d3
    lsr.w   #2,d3
    move.w  d0,d6
    move.w  d0,d4
    ror.w   #2,d4
    and.w   #0xc000,d4
    or.w    d4,d3
    move.l  d3,d4
    add.l   d3,d3
    add.l   d3,d3
    add.l   d4,d3
    add.l   d5,d3
    moveq   #0,d4
    move.w  14(a0),d4
    add.l   d4,d3
    move.w  d3,14(a0)
    swap    d3
    moveq   #0,d5
    move.w  d3,d5
    move.w  d1,d0
    swap    d0
    moveq   #0,d1

    | Column 16
    moveq   #0,d3
    move.w  d6,d3
    lsr.w   #2,d3
    move.w  d0,d6
    move.w  d0,d4
    ror.w   #2,d4
    and.w   #0xc000,d4
    or.w    d4,d3
    move.l  d3,d4
    add.l   d3,d3
    add.l   d3,d3
    add.l   d4,d3
    add.l   d5,d3
    moveq   #0,d4
    move.w  12(a0),d4
    add.l   d4,d3
    move.w  d3,12(a0)
    swap    d3
    moveq   #0,d5
    move.w  d3,d5
    move.w  d1,d0
    swap    d0
    moveq   #0,d1

    | Column 17
    moveq   #0,d3
    move.w  d6,d3
    lsr.w   #2,d3
    move.w  d0,d6
    move.w  d0,d4
    ror.w   #2,d4
    and.w   #0xc000,d4
    or.w    d4,d3
    move.l  d3,d4
    add.l   d3,d3
    add.l   d3,d3
    add.l   d4,d3
    add.l   d5,d3
    moveq   #0,d4
    move.w  18(a0),d4
    add.l   d4,d3
    move.w  d3,18(a0)
    swap    d3
    moveq   #0,d5
    move.w  d3,d5
    swap    d5
    moveq   #0,d3
    move.w  18(a0),d3
    add.l   d3,d5
    move.l  d5,16(a0)
.Lpoly_fold:
    move.l  16(a0),d0
    lsr.l   #2,d0
    beq.s   .Lpoly_canon
    andi.l  #3,16(a0)
    move.l  d0,d1
    add.l   d0,d0
    add.l   d0,d0
    add.l   d1,d0
    add.l   d0,(a0)
    move.l  4(a0),d1
    addx.l  d7,d1
    move.l  d1,4(a0)
    move.l  8(a0),d1
    addx.l  d7,d1
    move.l  d1,8(a0)
    move.l  12(a0),d1
    addx.l  d7,d1
    move.l  d1,12(a0)
    move.l  16(a0),d1
    addx.l  d7,d1
    move.l  d1,16(a0)
    bra.s   .Lpoly_fold
.Lpoly_canon:
    cmpi.l  #3,16(a0)
    bne.s   .Lpoly_done
    moveq   #-1,d0
    cmp.l   12(a0),d0
    bne.s   .Lpoly_done
    cmp.l   8(a0),d0
    bne.s   .Lpoly_done
    cmp.l   4(a0),d0
    bne.s   .Lpoly_done
    cmpi.l  #-5,(a0)
    blo.s   .Lpoly_done
    addq.l  #5,(a0)
    clr.l   4(a0)
    clr.l   8(a0)
    clr.l   12(a0)
    clr.l   16(a0)
.Lpoly_done:
    lea     20(sp),sp
    movem.l (sp)+,d2-d7/a2-a4
    rts

| Z = S*R   ->  A = Z mod P
.set Z0,0
.set Z1,4
.set Z2,8
.set Z3,12
.set Z4,16
.set Z5,20
.set Z6,24
.set Z7,28
.set Z8,32

| a0 -> Z0...Z8
_mod5: .globl _mod5
    movem.l d2-d7/a2-a4,-(sp)     | Save registers

    lea     Z4(a0),a1             | Point to Z4

| ---- Mask and multiply by 5 ----
    moveq   #3,d6
    move.l  (a1)+,d0              | Load Z4
    move.l  d0,d1
    and.l   d6,d0                 | Z4 & 3
    move.l  d0,a4                 | Save masked value
    sub.l   d0,d1                 | d1 = Z4 - (Z4&3)

    move.l  (a1)+,d2              | Z5
    move.l  (a1)+,d3              | Z6
    move.l  (a1)+,d4              | Z7
    move.l  (a1),d5               | Z8

    move.l  d1,d0                 | Copy Z4..Z8
    move.l  d2,d6
    move.l  d3,d7
    move.l  d4,a1
    move.l  d5,a2

    | Shift right by 2 (divide by 4)
    lsr.l   #1,d5
    roxr.l  #1,d4
    roxr.l  #1,d3
    roxr.l  #1,d2
    roxr.l  #1,d1
    lsr.l   #1,d5
    roxr.l  #1,d4
    roxr.l  #1,d3
    roxr.l  #1,d2
    roxr.l  #1,d1

    | Add original -> yield *5
    add.l   d0,d1
    addx.l  d6,d2
    addx.l  d7,d3
    move.l  a1,d0
    addx.l  d0,d4
    move.l  a2,d0
    addx.l  d0,d5
    | Result *5 in d1..d5

| ---- Add Z ----
    move.l  a0,a1
    add.l   (a1)+,d1              | Add Z0
    move.l  (a1)+,d0
    addx.l  d0,d2                 | Add Z1
    move.l  (a1)+,d0
    addx.l  d0,d3                 | Add Z2
    move.l  (a1),d0
    addx.l  d0,d4                 | Add Z3
    move.l  a4,d0
    addx.l  d0,d5                 | Add masked Z4

| ---- Conditional subtraction ----
    moveq   #-1,d7                | 0xffffffff
    moveq   #3,d6
    cmp.l   d5,d6                 | Compare high limb with 3
    bhi.s   __Done
    blo.s   __Sub

    cmp.l   d4,d7                 | Check if all higher limbs are max
    bne.s   __Done
    cmp.l   d3,d7
    bne.s   __Done
    cmp.l   d2,d7
    bne.s   __Done
    moveq   #-5,d0                | 0xfffffffb
    cmp.l   d1,d0
    bhi.s   __Done

__Sub:
    moveq   #-5,d0
    sub.l   d0,d1
    subx.l  d7,d2
    subx.l  d7,d3
    subx.l  d7,d4
    subx.l  d6,d5

__Done:
    move.l  d1,(a0)+              | Store reduced result
    move.l  d2,(a0)+
    move.l  d3,(a0)+
    move.l  d4,(a0)+
    move.l  d5,(a0)

    movem.l (sp)+,d2-d7/a2-a4     | Restore registers
    rts                           | Return
