# ----------------------------------------------------------------------
# poly-comba.asm - 68020+ Poly1305 multiply and reduce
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
#   - _addmodmul: computes (A+N)*R mod P
#
# Notes:
#   - Inputs: a0 = A (also S as output), a1 = N, a2 = R
#   - Native 32-bit Comba, integrated reduction; R4 must be zero.
#   - Designed for Motorola 68020 (680x0 family).
# ----------------------------------------------------------------------

.globl _addmodmul
_addmodmul:
    movem.l d2-d7/a2-a3,-(sp)
    lea -20(sp),sp
    | S = A+N, copied before overwriting A.
    move.l 0(a0),d0
    move.l 0(a1),d1
    add.l d1,d0
    move.l d0,0(sp)
    move.l 4(a0),d0
    move.l 4(a1),d1
    addx.l d1,d0
    move.l d0,4(sp)
    move.l 8(a0),d0
    move.l 8(a1),d1
    addx.l d1,d0
    move.l d0,8(sp)
    move.l 12(a0),d0
    move.l 12(a1),d1
    addx.l d1,d0
    move.l d0,12(sp)
    move.l 16(a0),d0
    move.l 16(a1),d1
    addx.l d1,d0
    move.l d0,16(sp)
    moveq #0,d1
    moveq #0,d2
    moveq #0,d3
    moveq #0,d7
    move.l a0,a3
    moveq #0,d0

    | Column 0
    move.l 0(sp),d5
    mulu.l 0(a2),d6,d5
    add.l d5,d1
    addx.l d6,d2
    addx.l d7,d3
    move.l d1,(a3)+
    moveq #0,d1

    | Column 1
    move.l 0(sp),d5
    mulu.l 4(a2),d6,d5
    add.l d5,d2
    addx.l d6,d3
    addx.l d7,d1
    move.l 4(sp),d5
    mulu.l 0(a2),d6,d5
    add.l d5,d2
    addx.l d6,d3
    addx.l d7,d1
    move.l d2,(a3)+
    moveq #0,d2

    | Column 2
    move.l 0(sp),d5
    mulu.l 8(a2),d6,d5
    add.l d5,d3
    addx.l d6,d1
    addx.l d7,d2
    move.l 4(sp),d5
    mulu.l 4(a2),d6,d5
    add.l d5,d3
    addx.l d6,d1
    addx.l d7,d2
    move.l 8(sp),d5
    mulu.l 0(a2),d6,d5
    add.l d5,d3
    addx.l d6,d1
    addx.l d7,d2
    move.l d3,(a3)+
    moveq #0,d3

    | Column 3
    move.l 0(sp),d5
    mulu.l 12(a2),d6,d5
    add.l d5,d1
    addx.l d6,d2
    addx.l d7,d3
    move.l 4(sp),d5
    mulu.l 8(a2),d6,d5
    add.l d5,d1
    addx.l d6,d2
    addx.l d7,d3
    move.l 8(sp),d5
    mulu.l 4(a2),d6,d5
    add.l d5,d1
    addx.l d6,d2
    addx.l d7,d3
    move.l 12(sp),d5
    mulu.l 0(a2),d6,d5
    add.l d5,d1
    addx.l d6,d2
    addx.l d7,d3
    move.l d1,(a3)+
    moveq #0,d1

    | Column 4
    move.l 4(sp),d5
    mulu.l 12(a2),d6,d5
    add.l d5,d2
    addx.l d6,d3
    addx.l d7,d1
    move.l 8(sp),d5
    mulu.l 8(a2),d6,d5
    add.l d5,d2
    addx.l d6,d3
    addx.l d7,d1
    move.l 12(sp),d5
    mulu.l 4(a2),d6,d5
    add.l d5,d2
    addx.l d6,d3
    addx.l d7,d1
    move.l 16(sp),d5
    mulu.l 0(a2),d6,d5
    add.l d5,d2
    addx.l d6,d3
    addx.l d7,d1
    move.l d2,d4
    move.l d2,d5
    and.l #3,d5
    move.l d5,(a3)
    move.l a0,a3
    moveq #0,d2

    | Column 5
    move.l 8(sp),d5
    mulu.l 12(a2),d6,d5
    add.l d5,d3
    addx.l d6,d1
    addx.l d7,d2
    move.l 12(sp),d5
    mulu.l 8(a2),d6,d5
    add.l d5,d3
    addx.l d6,d1
    addx.l d7,d2
    move.l 16(sp),d5
    mulu.l 4(a2),d6,d5
    add.l d5,d3
    addx.l d6,d1
    addx.l d7,d2
    move.l d4,d5
    lsr.l #2,d5
    move.l d3,d6
    ror.l #2,d6
    and.l #0xc0000000,d6
    or.l d6,d5
    move.l d3,d4
    mulu.l #5,d6,d5
    add.l d0,d5
    addx.l d7,d6
    add.l (a3),d5
    addx.l d7,d6
    move.l d5,(a3)+
    move.l d6,d0
    moveq #0,d3

    | Column 6
    move.l 12(sp),d5
    mulu.l 12(a2),d6,d5
    add.l d5,d1
    addx.l d6,d2
    addx.l d7,d3
    move.l 16(sp),d5
    mulu.l 8(a2),d6,d5
    add.l d5,d1
    addx.l d6,d2
    addx.l d7,d3
    move.l d4,d5
    lsr.l #2,d5
    move.l d1,d6
    ror.l #2,d6
    and.l #0xc0000000,d6
    or.l d6,d5
    move.l d1,d4
    mulu.l #5,d6,d5
    add.l d0,d5
    addx.l d7,d6
    add.l (a3),d5
    addx.l d7,d6
    move.l d5,(a3)+
    move.l d6,d0
    moveq #0,d1

    | Column 7
    move.l 16(sp),d5
    mulu.l 12(a2),d6,d5
    add.l d5,d2
    addx.l d6,d3
    addx.l d7,d1
    move.l d4,d5
    lsr.l #2,d5
    move.l d2,d6
    ror.l #2,d6
    and.l #0xc0000000,d6
    or.l d6,d5
    move.l d2,d4
    mulu.l #5,d6,d5
    add.l d0,d5
    addx.l d7,d6
    add.l (a3),d5
    addx.l d7,d6
    move.l d5,(a3)+
    move.l d6,d0
    moveq #0,d2

    | Column 8
    move.l d4,d5
    lsr.l #2,d5
    move.l d3,d6
    ror.l #2,d6
    and.l #0xc0000000,d6
    or.l d6,d5
    move.l d3,d4
    mulu.l #5,d6,d5
    add.l d0,d5
    addx.l d7,d6
    add.l (a3),d5
    addx.l d7,d6
    move.l d5,(a3)+
    move.l d6,d0
    lsr.l #2,d4
    move.l d4,d5
    lsl.l #2,d5
    add.l d4,d5
    add.l d0,d5
    add.l d5,(a3)
.Lfold:
    move.l (a3),d0
    lsr.l #2,d0
    beq.s .Lcanonical
    and.l #3,(a3)
    move.l d0,d1
    lsl.l #2,d0
    add.l d1,d0
    move.l a0,a1
    moveq #3,d2
    add.l d0,(a1)+
.Lcarry:
    bcc.s .Lfold
    addq.l #1,(a1)+
    dbf d2,.Lcarry
    bra.s .Lfold
.Lcanonical:
    cmp.l #3,(a3)
    bne.s .Ldone
    moveq #-1,d0
    cmp.l 12(a0),d0
    bne.s .Ldone
    cmp.l 8(a0),d0
    bne.s .Ldone
    cmp.l 4(a0),d0
    bne.s .Ldone
    moveq #-5,d0
    cmp.l (a0),d0
    bhi.s .Ldone
    sub.l d0,(a0)
    clr.l 4(a0)
    clr.l 8(a0)
    clr.l 12(a0)
    clr.l 16(a0)
.Ldone:
    lea 20(sp),sp
    movem.l (sp)+,d2-d7/a2-a3
    rts
