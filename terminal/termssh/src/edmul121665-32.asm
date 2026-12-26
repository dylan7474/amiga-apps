# ----------------------------------------------------------------------
# edmul121665-32.asm - 68020 assembly routine for Edwards curve multiplication by constant 121665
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
# Function:
#   _edmul121665_32: multiply input by constant 121665 and reduce modulo curve prime
#
#   Optimized constant multiplication; result < 2^255 (not canonical).
# ----------------------------------------------------------------------

.globl _edmul121665_32
_edmul121665_32:
    movem.l d2-d4,-(sp)
    moveq   #0,d4
    moveq   #0,d3
    move.l  #121665,d1
    mulu.l  (a1)+,d2,d1
    add.l   d3,d1
    move.l  d1,(a0)+
    addx.l  d4,d2
    move.l  #121665,d1
    mulu.l  (a1)+,d3,d1
    add.l   d2,d1
    move.l  d1,(a0)+
    addx.l  d4,d3
    move.l  #121665,d1
    mulu.l  (a1)+,d2,d1
    add.l   d3,d1
    move.l  d1,(a0)+
    addx.l  d4,d2
    move.l  #121665,d1
    mulu.l  (a1)+,d3,d1
    add.l   d2,d1
    move.l  d1,(a0)+
    addx.l  d4,d3
    move.l  #121665,d1
    mulu.l  (a1)+,d2,d1
    add.l   d3,d1
    move.l  d1,(a0)+
    addx.l  d4,d2
    move.l  #121665,d1
    mulu.l  (a1)+,d3,d1
    add.l   d2,d1
    move.l  d1,(a0)+
    addx.l  d4,d3
    move.l  #121665,d1
    mulu.l  (a1)+,d2,d1
    add.l   d3,d1
    move.l  d1,(a0)+
    addx.l  d4,d2
    move.l  #121665,d1
    mulu.l  (a1)+,d3,d1
    add.l   d2,d1
    move.l  d1,(a0)+
    addx.l  d4,d3
    move.l  -4(a0),d2
    add.l   d2,d2
    addx.l  d3,d3
    beq.s   .Ldone
    lea     -32(a0),a0
    bclr    #7,28(a0)
    mulu.l  #19,d3
    move.l  d3,d2
.Lfold:
    add.l   d2,(a0)
    bcc.s   .Lcheck
    move.l  a0,a1
    moveq   #6,d0
.Lcarry:
    addq.l  #4,a1
    addq.l  #1,(a1)
    dbcc    d0,.Lcarry
.Lcheck:
    btst    #7,28(a0)
    beq.s   .Ldone
    bclr    #7,28(a0)
    moveq   #19,d2
    bra.s   .Lfold
.Ldone:
    movem.l (sp)+,d2-d4
    rts
