# ----------------------------------------------------------------------
# edsquare32.asm - 68020 assembly routine for Edwards curve squaring (32-bit limbs)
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
#   - _edsquare32: squaring routine for Edwards curve field elements (32-bit words)
#
# Notes:
#   - Uses native mulu.l (32×3->64) available on 68020+.
#   - Comba square with integrated reduction modulo 2^255-19.
#   - Designed for Motorola 68020+ (680x0 family).
# ----------------------------------------------------------------------

.globl _edsquare32
_edsquare32:
    movem.l d2-d7/a2-a6,-(sp)
    lea     -32(sp),sp
    move.l  sp,a3
    move.l  4(a1),d0
    move.l  8(a1),d4
    move.l  12(a1),a2
    move.l  16(a1),a4
    move.l  20(a1),a5
    move.l  24(a1),a6
    moveq   #0,d7
    move.l  (a1),d1
    mulu.l  d1,d2,d1
    moveq   #0,d3
    move.l  d1,(a3)+
    moveq   #0,d1

    | ---- limb 1: accumulator d1:d3:d2
    move.l  (a1),d5
    mulu.l  d0,d6,d5
    add.l   d5,d2
    addx.l  d6,d3
    addx.l  d7,d1
    add.l   d5,d2
    addx.l  d6,d3
    addx.l  d7,d1
    move.l  d2,(a3)+
    moveq   #0,d2

    | ---- limb 2: accumulator d2:d1:d3
    move.l  (a1),d5
    mulu.l  d4,d6,d5
    add.l   d5,d3
    addx.l  d6,d1
    addx.l  d7,d2
    add.l   d5,d3
    addx.l  d6,d1
    addx.l  d7,d2
    move.l  d0,d5
    mulu.l  d0,d6,d5
    add.l   d5,d3
    addx.l  d6,d1
    addx.l  d7,d2
    move.l  d3,(a3)+
    moveq   #0,d3

    | ---- limb 3: accumulator d3:d2:d1
    move.l  (a1),d5
    move.l  a2,d6
    mulu.l  d6,d6,d5
    add.l   d5,d1
    addx.l  d6,d2
    addx.l  d7,d3
    add.l   d5,d1
    addx.l  d6,d2
    addx.l  d7,d3
    move.l  d4,d5
    mulu.l  d0,d6,d5
    add.l   d5,d1
    addx.l  d6,d2
    addx.l  d7,d3
    add.l   d5,d1
    addx.l  d6,d2
    addx.l  d7,d3
    move.l  d1,(a3)+
    moveq   #0,d1

    | ---- limb 4: accumulator d1:d3:d2
    move.l  (a1),d5
    move.l  a4,d6
    mulu.l  d6,d6,d5
    add.l   d5,d2
    addx.l  d6,d3
    addx.l  d7,d1
    add.l   d5,d2
    addx.l  d6,d3
    addx.l  d7,d1
    move.l  a2,d5
    mulu.l  d0,d6,d5
    add.l   d5,d2
    addx.l  d6,d3
    addx.l  d7,d1
    add.l   d5,d2
    addx.l  d6,d3
    addx.l  d7,d1
    move.l  d4,d5
    mulu.l  d4,d6,d5
    add.l   d5,d2
    addx.l  d6,d3
    addx.l  d7,d1
    move.l  d2,(a3)+
    moveq   #0,d2

    | ---- limb 5: accumulator d2:d1:d3
    move.l  (a1),d5
    move.l  a5,d6
    mulu.l  d6,d6,d5
    add.l   d5,d3
    addx.l  d6,d1
    addx.l  d7,d2
    add.l   d5,d3
    addx.l  d6,d1
    addx.l  d7,d2
    move.l  a4,d5
    mulu.l  d0,d6,d5
    add.l   d5,d3
    addx.l  d6,d1
    addx.l  d7,d2
    add.l   d5,d3
    addx.l  d6,d1
    addx.l  d7,d2
    move.l  a2,d5
    mulu.l  d4,d6,d5
    add.l   d5,d3
    addx.l  d6,d1
    addx.l  d7,d2
    add.l   d5,d3
    addx.l  d6,d1
    addx.l  d7,d2
    move.l  d3,(a3)+
    moveq   #0,d3

    | ---- limb 6: accumulator d3:d2:d1
    move.l  (a1),d5
    move.l  a6,d6
    mulu.l  d6,d6,d5
    add.l   d5,d1
    addx.l  d6,d2
    addx.l  d7,d3
    add.l   d5,d1
    addx.l  d6,d2
    addx.l  d7,d3
    move.l  a5,d5
    mulu.l  d0,d6,d5
    add.l   d5,d1
    addx.l  d6,d2
    addx.l  d7,d3
    add.l   d5,d1
    addx.l  d6,d2
    addx.l  d7,d3
    move.l  a4,d5
    mulu.l  d4,d6,d5
    add.l   d5,d1
    addx.l  d6,d2
    addx.l  d7,d3
    add.l   d5,d1
    addx.l  d6,d2
    addx.l  d7,d3
    move.l  a2,d5
    move.l  a2,d6
    mulu.l  d6,d6,d5
    add.l   d5,d1
    addx.l  d6,d2
    addx.l  d7,d3
    move.l  d1,(a3)+
    moveq   #0,d1

    | ---- limb 7: accumulator d1:d3:d2
    move.l  (a1),d5
    mulu.l  28(a1),d6,d5
    add.l   d5,d2
    addx.l  d6,d3
    addx.l  d7,d1
    add.l   d5,d2
    addx.l  d6,d3
    addx.l  d7,d1
    move.l  a6,d5
    mulu.l  d0,d6,d5
    add.l   d5,d2
    addx.l  d6,d3
    addx.l  d7,d1
    add.l   d5,d2
    addx.l  d6,d3
    addx.l  d7,d1
    move.l  a5,d5
    mulu.l  d4,d6,d5
    add.l   d5,d2
    addx.l  d6,d3
    addx.l  d7,d1
    add.l   d5,d2
    addx.l  d6,d3
    addx.l  d7,d1
    move.l  a2,d5
    move.l  a4,d6
    mulu.l  d6,d6,d5
    add.l   d5,d2
    addx.l  d6,d3
    addx.l  d7,d1
    add.l   d5,d2
    addx.l  d6,d3
    addx.l  d7,d1
    move.l  d2,(a3)+
    moveq   #0,d2

    | ---- limb 8: accumulator d2:d1:d3
    move.l  28(a1),a1
    move.l  sp,a3
    move.l  a1,d5
    mulu.l  d0,d6,d5
    add.l   d5,d3
    addx.l  d6,d1
    addx.l  d7,d2
    add.l   d5,d3
    addx.l  d6,d1
    addx.l  d7,d2
    move.l  a6,d5
    mulu.l  d4,d6,d5
    add.l   d5,d3
    addx.l  d6,d1
    addx.l  d7,d2
    add.l   d5,d3
    addx.l  d6,d1
    addx.l  d7,d2
    move.l  a2,d5
    move.l  a5,d6
    mulu.l  d6,d6,d5
    add.l   d5,d3
    addx.l  d6,d1
    addx.l  d7,d2
    add.l   d5,d3
    addx.l  d6,d1
    addx.l  d7,d2
    move.l  a4,d5
    move.l  a4,d6
    mulu.l  d6,d6,d5
    add.l   d5,d3
    addx.l  d6,d1
    addx.l  d7,d2
    moveq   #38,d5
    mulu.l  d3,d6,d5
    add.l   (a3)+,d5
    addx.l  d7,d6
    move.l  d5,(a0)+
    move.l  d6,d0
    moveq   #0,d3

    | ---- limb 9: accumulator d3:d2:d1
    move.l  a1,d5
    mulu.l  d4,d6,d5
    add.l   d5,d1
    addx.l  d6,d2
    addx.l  d7,d3
    add.l   d5,d1
    addx.l  d6,d2
    addx.l  d7,d3
    move.l  a2,d5
    move.l  a6,d6
    mulu.l  d6,d6,d5
    add.l   d5,d1
    addx.l  d6,d2
    addx.l  d7,d3
    add.l   d5,d1
    addx.l  d6,d2
    addx.l  d7,d3
    move.l  a4,d5
    move.l  a5,d6
    mulu.l  d6,d6,d5
    add.l   d5,d1
    addx.l  d6,d2
    addx.l  d7,d3
    add.l   d5,d1
    addx.l  d6,d2
    addx.l  d7,d3
    moveq   #38,d5
    mulu.l  d1,d6,d5
    add.l   (a3)+,d5
    addx.l  d7,d6
    add.l   d0,d5
    addx.l  d7,d6
    move.l  d5,(a0)+
    move.l  d6,d0
    moveq   #0,d1

    | ---- limb 10: accumulator d1:d3:d2
    move.l  a2,d5
    move.l  a1,d6
    mulu.l  d6,d6,d5
    add.l   d5,d2
    addx.l  d6,d3
    addx.l  d7,d1
    add.l   d5,d2
    addx.l  d6,d3
    addx.l  d7,d1
    move.l  a4,d5
    move.l  a6,d6
    mulu.l  d6,d6,d5
    add.l   d5,d2
    addx.l  d6,d3
    addx.l  d7,d1
    add.l   d5,d2
    addx.l  d6,d3
    addx.l  d7,d1
    move.l  a5,d5
    move.l  a5,d6
    mulu.l  d6,d6,d5
    add.l   d5,d2
    addx.l  d6,d3
    addx.l  d7,d1
    moveq   #38,d5
    mulu.l  d2,d6,d5
    add.l   (a3)+,d5
    addx.l  d7,d6
    add.l   d0,d5
    addx.l  d7,d6
    move.l  d5,(a0)+
    move.l  d6,d0
    moveq   #0,d2

    | ---- limb 11: accumulator d2:d1:d3
    move.l  a4,d5
    move.l  a1,d6
    mulu.l  d6,d6,d5
    add.l   d5,d3
    addx.l  d6,d1
    addx.l  d7,d2
    add.l   d5,d3
    addx.l  d6,d1
    addx.l  d7,d2
    move.l  a5,d5
    move.l  a6,d6
    mulu.l  d6,d6,d5
    add.l   d5,d3
    addx.l  d6,d1
    addx.l  d7,d2
    add.l   d5,d3
    addx.l  d6,d1
    addx.l  d7,d2
    moveq   #38,d5
    mulu.l  d3,d6,d5
    add.l   (a3)+,d5
    addx.l  d7,d6
    add.l   d0,d5
    addx.l  d7,d6
    move.l  d5,(a0)+
    move.l  d6,d0
    moveq   #0,d3

    | ---- limb 12: accumulator d3:d2:d1
    move.l  a5,d5
    move.l  a1,d6
    mulu.l  d6,d6,d5
    add.l   d5,d1
    addx.l  d6,d2
    addx.l  d7,d3
    add.l   d5,d1
    addx.l  d6,d2
    addx.l  d7,d3
    move.l  a6,d5
    move.l  a6,d6
    mulu.l  d6,d6,d5
    add.l   d5,d1
    addx.l  d6,d2
    addx.l  d7,d3
    moveq   #38,d5
    mulu.l  d1,d6,d5
    add.l   (a3)+,d5
    addx.l  d7,d6
    add.l   d0,d5
    addx.l  d7,d6
    move.l  d5,(a0)+
    move.l  d6,d0
    moveq   #0,d1

    | ---- limb 13: accumulator d1:d3:d2
    move.l  a6,d5
    move.l  a1,d6
    mulu.l  d6,d6,d5
    add.l   d5,d2
    addx.l  d6,d3
    addx.l  d7,d1
    add.l   d5,d2
    addx.l  d6,d3
    addx.l  d7,d1
    moveq   #38,d5
    mulu.l  d2,d6,d5
    add.l   (a3)+,d5
    addx.l  d7,d6
    add.l   d0,d5
    addx.l  d7,d6
    move.l  d5,(a0)+
    move.l  d6,d0
    moveq   #0,d2

    | ---- limb 14: accumulator d2:d1:d3
    move.l  a1,d5
    move.l  a1,d6
    mulu.l  d6,d6,d5
    add.l   d5,d3
    addx.l  d6,d1
    addx.l  d7,d2
    moveq   #38,d5
    mulu.l  d3,d6,d5
    add.l   (a3)+,d5
    addx.l  d7,d6
    add.l   d0,d5
    addx.l  d7,d6
    move.l  d5,(a0)+
    move.l  d6,d0
    moveq   #0,d3

    | ---- limb 15: accumulator d3:d2:d1
    moveq   #38,d5
    mulu.l  d1,d6,d5
    add.l   (a3)+,d5
    addx.l  d7,d6
    add.l   d0,d5
    addx.l  d7,d6
    move.l  d5,(a0)+
    move.l  d6,d0
    mulu.w  #38,d0
.Lfold:
    lea     -32(a0),a3
    move.l  (a3),d5
    add.l   d0,d5
    move.l  d5,(a3)+
    moveq   #6,d4
.Lc:
    move.l  (a3),d5
    addx.l  d7,d5
    move.l  d5,(a3)+
    dbf     d4,.Lc
    moveq   #0,d0
    addx.l  d0,d0
    beq.s   .Lnormalize
    moveq   #38,d0
    bra.s   .Lfold
.Lnormalize:
    lea     -32(a0),a3
    btst    #7,28(a3)
    beq.s   .Ldone
    bclr    #7,28(a3)
    move.l  (a3),d5
    add.l   #19,d5
    move.l  d5,(a3)+
    moveq   #6,d4
.Ln:
    move.l  (a3),d5
    addx.l  d7,d5
    move.l  d5,(a3)+
    dbf     d4,.Ln
    bra.s   .Lnormalize
.Ldone:
    lea     32(sp),sp
    movem.l (sp)+,d2-d7/a2-a6
    rts
