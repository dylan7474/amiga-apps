/*
 * crypto SHA-256 implementation (FIPS 180-4)
 * Copyright (C) 2024-2025  Stefan Franke <stefan@franke.ms>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License,
 * or (at your option) any later version (GPLv3+).
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 *
 * ----------------------------------------------------------------------
 * Project: crypto
 * Module: SHA-256
 *
 * Purpose:
 *  - Provide a straightforward implementation of SHA-256 as specified in NIST FIPS 180-4
 *  - Support digest(), update(), reset(), and clone() operations
 *  - Designed for Amiga and cross-platform builds
 *
 * Notes:
 *  - SHA-256 produces a 256-bit (32-byte) digest
 *  - This implementation follows the standard round constants and message schedule
 *  - Contributions must preserve author attribution and GPL licensing
 * ----------------------------------------------------------------------
 */

#include <string.h>
#include <stdio.h>
#include "sha256.h"

static inline unsigned int rol(unsigned int value, int bits) {
	return (value << bits) | (value >> (32 - bits));
}

#ifdef __AMIGA__
__attribute((section(".text.256")))
#endif
const static uint32_t K256[64] = { 0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01,
		0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa,
		0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138,
		0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624,
		0xf40e3585, 0x106aa070, 0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f,
		0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2 };

SHA256::SHA256() :
		MessageDigest(64) {
	reset();
}

void SHA256::transform() {
	unsigned i = 0;
	uint32_t *block = _block;
	uint8_t *d = (uint8_t*) data;

	// convert to int
#if defined(__BYTE_ORDER__) && (__BYTE_ORDER__ == __ORDER_BIG_ENDIAN__)
	// big endian input: the caller guarantees an even address -- the 68k
	// needs that for the long accesses below -- so load whole words.
	if (1) {
		typedef uint32_t __attribute__((may_alias)) u32a;
		u32a const *p = (u32a const *) d;
		for (i = 0; i < 16; ++i)
			block[i] = p[i];
	} else
#endif
	for (unsigned j = 0; i < 16; j += 4, ++i) {
		block[i] = ((uint32_t) d[j] << 24) | ((uint32_t) d[j + 1] << 16) | ((uint32_t) d[j + 2] << 8) | d[j + 3];
	}

	for (; i < 64; ++i) {
		uint32_t s0 = rol(block[i - 15], 25) ^ rol(block[i - 15], 14) ^ (block[i - 15] >> 3);
		uint32_t s1 = rol(block[i - 2], 15) ^ rol(block[i - 2], 13) ^ (block[i - 2] >> 10);
		block[i] = block[i - 16] + s0 + block[i - 7] + s1;
	}

	/* Copy context->state[] to working vars */
	uint32_t t0, t1, t2, t3, t4, t5, t6, t7;

	t0 = state0;
	t1 = state1;
	t2 = state2;
	t3 = state3;
	t4 = state4;
	t5 = state5;
	t6 = state6;
	t7 = state7;

	uint32_t const *k = K256;
	for (i = 0; i < 64; i += 8) {
		auto round = [&](uint32_t &a, uint32_t &b, uint32_t &c, uint32_t &dd,
				uint32_t &e, uint32_t &f, uint32_t &g, uint32_t &h, unsigned w) {
			uint32_t s0 = rol(a, 30) ^ rol(a, 19) ^ rol(a, 10);
			uint32_t maj = ((b ^ c) & a) ^ (b & c);
			uint32_t s1 = rol(e, 26) ^ rol(e, 21) ^ rol(e, 7);
			uint32_t ch = g ^ (e & (f ^ g));
			uint32_t add1 = h + s1 + ch + k[w] + block[w];
			dd += add1;
			h = add1 + s0 + maj;
		};
		round(t0, t1, t2, t3, t4, t5, t6, t7, i + 0);
		round(t7, t0, t1, t2, t3, t4, t5, t6, i + 1);
		round(t6, t7, t0, t1, t2, t3, t4, t5, i + 2);
		round(t5, t6, t7, t0, t1, t2, t3, t4, i + 3);
		round(t4, t5, t6, t7, t0, t1, t2, t3, i + 4);
		round(t3, t4, t5, t6, t7, t0, t1, t2, i + 5);
		round(t2, t3, t4, t5, t6, t7, t0, t1, i + 6);
		round(t1, t2, t3, t4, t5, t6, t7, t0, i + 7);
	}

	/* Add the working vars back into context.state[] */
	state0 += t0; // a
	state1 += t1; // b
	state2 += t2; // c
	state3 += t3; // d
	state4 += t4; // e
	state5 += t5; // f
	state6 += t6; // g
	state7 += t7; // h
}

/**
 * Initialize new context
 */
void SHA256::reset() {
	state0 = 0x6a09e667;
	state1 = 0xbb67ae85;
	state2 = 0x3c6ef372;
	state3 = 0xa54ff53a;
	state4 = 0x510e527f;
	state5 = 0x9b05688c;
	state6 = 0x1f83d9ab;
	state7 = 0x5be0cd19;
	/**/
	count = 0;
}

void SHA256::__getDigest(unsigned char *r) {
#if defined(__BYTE_ORDER__) && (__BYTE_ORDER__ == __ORDER_BIG_ENDIAN__)
	// the digest is the state in big-endian byte order; the target is even
	// aligned as the 68k needs it for the long accesses below.
	if (1) {
		typedef uint32_t __attribute__((may_alias)) u32a;
		u32a *o = (u32a *) r;
		o[0] = state0;
		o[1] = state1;
		o[2] = state2;
		o[3] = state3;
		o[4] = state4;
		o[5] = state5;
		o[6] = state6;
		o[7] = state7;
		return;
	}
#endif
	uint8_t *i = (uint8_t*) r;
	*i++ = state0 >> 24;
	*i++ = state0 >> 16;
	*i++ = state0 >> 8;
	*i++ = state0;
	*i++ = state1>> 24;
	*i++ = state1>> 16;
	*i++ = state1>> 8;
	*i++ = state1;
	*i++ = state2>> 24;
	*i++ = state2>> 16;
	*i++ = state2>> 8;
	*i++ = state2;
	*i++ = state3>> 24;
	*i++ = state3>> 16;
	*i++ = state3>> 8;
	*i++ = state3;
	*i++ = state4>> 24;
	*i++ = state4>> 16;
	*i++ = state4>> 8;
	*i++ = state4;
	*i++ = state5>> 24;
	*i++ = state5>> 16;
	*i++ = state5>> 8;
	*i++ = state5;
	*i++ = state6>> 24;
	*i++ = state6>> 16;
	*i++ = state6>> 8;
	*i++ = state6;
	*i++ = state7>> 24;
	*i++ = state7>> 16;
	*i++ = state7>> 8;
	*i = state7;
}

unsigned SHA256::len() const {
	return 32;
}

MessageDigest * SHA256::clone() const {
	return new SHA256(*this);
}
