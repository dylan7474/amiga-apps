# ----------------------------------------------------------------------
# fastmath-mul16.asm - 68000 assembly routines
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
# Contents: variable-length Comba multiplication and squaring.
# Inputs: a0=dst, a1=A, a2=B (mul), d0=len in uint32_t limbs.
# Output: 2*len uint32_t limbs, least significant longword first.
# Destination may overlap inputs. len <= 0 is a no-op.
# Preserve a1; a0 advances by 8*len bytes. d0/d1 and CCR clobbered.
# 68000+

.globl _bm16_mul
_bm16_mul:
    tst.l   d0
    ble     .L16_mul_return
    movem.l d2-d7/a1-a6,-(sp)
    move.l  d0,d5
    move.l  sp,a5
    move.l  d5,d3
    lsl.l   #2,d3
    move.l  a2,a3
    adda.l  d3,a3
    move.l  d5,d0
.L16_mul_copy_a2:
    move.l  -(a3),d1
    swap    d1
    move.l  d1,-(sp)
    subq.l  #1,d0
    bne     .L16_mul_copy_a2
    move.l  sp,a2
    move.l  a1,a3
    adda.l  d3,a3
    move.l  d5,d0
.L16_mul_copy_a1:
    move.l  -(a3),d1
    swap    d1
    move.l  d1,-(sp)
    subq.l  #1,d0
    bne     .L16_mul_copy_a1
    move.l  sp,a1
    add.l   d5,d5
    moveq   #0,d1
    moveq   #0,d2
    moveq   #0,d6
    moveq   #0,d4
    suba.l  a6,a6
.L16_mul_diagonal:
    move.l  a6,d0
    cmp.l   d5,d0
    bhs     .L16_mul_upper
    move.l  a1,a3
    addq.l  #1,d0
    move.l  d0,d3
    lsl.l   #1,d3
    move.l  a2,a4
    adda.l  d3,a4
    bra     .L16_mul_ready
.L16_mul_upper:
    sub.l   d5,d0
    addq.l  #1,d0
    move.l  d0,d3
    lsl.l   #1,d3
    move.l  a1,a3
    adda.l  d3,a3
    neg.l   d0
    add.l   d5,d0
    move.l  d5,d3
    lsl.l   #1,d3
    move.l  a2,a4
    adda.l  d3,a4
.L16_mul_ready:
.L16_mul_inner:
    move.w  (a3)+,d3
    mulu.w  -(a4),d3
    add.l   d3,d1
    addx.l  d4,d2
    subq.l  #1,d0
    bne     .L16_mul_inner
.L16_mul_store:
    move.l  a6,d3
    btst    #0,d3
    bne     .L16_mul_odd
    move.w  d1,d6
    bra     .L16_mul_shift
.L16_mul_odd:
    move.w  d1,(a0)+
    move.w  d6,(a0)+
.L16_mul_shift:
    move.w  d2,d1
    swap    d1
    clr.w   d2
    swap    d2
    addq.l  #1,a6
    move.l  d5,d3
    add.l   d3,d3
    subq.l  #1,d3
    cmp.l   a6,d3
    bne     .L16_mul_diagonal
    move.w  d1,(a0)+
    move.w  d6,(a0)+
    move.l  a5,sp
    movem.l (sp)+,d2-d7/a1-a6
.L16_mul_return:
    rts

.globl _bm16_square
_bm16_square:
    tst.l   d0
    ble     .L16_square_return
    movem.l d2-d7/a1-a6,-(sp)
    move.l  d0,d5
    move.l  sp,a5
    move.l  d5,d3
    lsl.l   #2,d3
    move.l  a1,a3
    adda.l  d3,a3
    move.l  d5,d0
.L16_square_copy_a1:
    move.l  -(a3),d1
    swap    d1
    move.l  d1,-(sp)
    subq.l  #1,d0
    bne     .L16_square_copy_a1
    move.l  sp,a1
    add.l   d5,d5
    move.l  a1,a2
    moveq   #0,d1
    moveq   #0,d2
    moveq   #0,d6
    moveq   #0,d4
    suba.l  a6,a6
.L16_square_diagonal:
    move.l  a6,d0
    cmp.l   d5,d0
    bhs     .L16_square_upper
    move.l  a1,a3
    addq.l  #1,d0
    move.l  d0,d3
    lsl.l   #1,d3
    move.l  a2,a4
    adda.l  d3,a4
    bra     .L16_square_ready
.L16_square_upper:
    sub.l   d5,d0
    addq.l  #1,d0
    move.l  d0,d3
    lsl.l   #1,d3
    move.l  a1,a3
    adda.l  d3,a3
    neg.l   d0
    add.l   d5,d0
    move.l  d5,d3
    lsl.l   #1,d3
    move.l  a2,a4
    adda.l  d3,a4
.L16_square_ready:
    lsr.l   #1,d0
    beq     .L16_square_self
.L16_square_inner:
    move.w  (a3)+,d3
    mulu.w  -(a4),d3
    add.l   d3,d1
    addx.l  d4,d2
    add.l   d3,d1
    addx.l  d4,d2
    subq.l  #1,d0
    bne     .L16_square_inner
.L16_square_self:
    move.l  a6,d0
    btst    #0,d0
    bne     .L16_square_store
    move.w  (a3)+,d3
    mulu.w  -(a4),d3
    add.l   d3,d1
    addx.l  d4,d2
.L16_square_store:
    move.l  a6,d3
    btst    #0,d3
    bne     .L16_square_odd
    move.w  d1,d6
    bra     .L16_square_shift
.L16_square_odd:
    move.w  d1,(a0)+
    move.w  d6,(a0)+
.L16_square_shift:
    move.w  d2,d1
    swap    d1
    clr.w   d2
    swap    d2
    addq.l  #1,a6
    move.l  d5,d3
    add.l   d3,d3
    subq.l  #1,d3
    cmp.l   a6,d3
    bne     .L16_square_diagonal
    move.w  d1,(a0)+
    move.w  d6,(a0)+
    move.l  a5,sp
    movem.l (sp)+,d2-d7/a1-a6
.L16_square_return:
    rts

