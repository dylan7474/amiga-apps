/*
 * crypto ChaCha20 / Poly1305 implementation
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
 * Purpose: Provide ChaCha20 stream cipher and Poly1305 authenticator,
 *          combined as ChaCha20-Poly1305 AEAD construction.
 *
 * Features:
 *  - ChaCha20: key setup, nonce setup, block function, stream generation
 *  - Poly1305: key setup, update, digest, modular reduction
 *  - ChaCha20Poly1305: AEAD wrapper with AAD support and authentication
 *
 * Notes:
 *  - Does work with SSL and SSH ob 68000 since alignment is ok.
 *    For general usage on 68000 change XOR to bytes!
 *  - Optimized for 32-bit word operations
 *  - Contributions must preserve author attribution and GPL licensing
 * ----------------------------------------------------------------------
 */
#include <string.h>
#include "bc.h"
#include "chacha20.h"
#include "fastmath32.h"

#ifdef __AMIGA__
#else
#include <endian.h>
#endif

#undef DEBUG
#ifdef DEBUG
#endif
#include <test.h>

// ---------------- ChaCha20 ----------------
ChaCha20::ChaCha20(): pos(64) {}

ChaCha20::~ChaCha20() {}

int ChaCha20::blockSize() const {
    return 1; // stream cipher, block size concept not used
}

void ChaCha20::decrypt(void* clearText, void const* cipherText) {
    // not used
}
void ChaCha20::encrypt(void* cipherText, void const* clearText) {
    // not used
}

int ChaCha20::setKey(void const* key, unsigned keyLen, bool) {
    uint8_t const* k = (uint8_t const*) key;
    state[0] = 0x61707865;
    state[1] = 0x3320646e;
    state[2] = 0x79622d32;
    state[3] = 0x6b206574;
    if (keyLen != 32)
        return false;

    for (int i = 0; i < keyLen; i += 4) {
        state[4 + (i >> 2)] = ((uint32_t) k[i + 0]) |
                              ((uint32_t) k[i + 1] << 8) |
                              ((uint32_t) k[i + 2] << 16) |
                              ((uint32_t) k[i + 3] << 24);
    }

    state[12] = 0; state[13] = 0;
    state[14] = 0; state[15] = 0;

    return true;
}

int ChaCha20::setNonce(void const* nonce, unsigned nonceLen) {
    uint8_t const* n = (uint8_t const*) nonce;
    if (nonceLen != 12)
        return false;

    for (int i = 0; i < nonceLen; i += 4) {
        state[13 + (i >> 2)] = ((uint32_t) n[i + 0]) |
                               ((uint32_t) n[i + 1] << 8) |
                               ((uint32_t) n[i + 2] << 16) |
                               ((uint32_t) n[i + 3] << 24);
    }
    pos = 64;
    return true;
}

#define RL(x,n) (((x)<<n) | ((x)>>(32-n)))

/* Little endian word store: on big endian the bytes must be reversed. */
static inline uint32_t le32(uint32_t x) {
#if defined(__BYTE_ORDER__) && (__BYTE_ORDER__ == __ORDER_BIG_ENDIAN__)
	return __builtin_bswap32(x);
#else
	return x;
#endif
}

/* Rotate by 16 is a word swap on 68k, much cheaper than a 16 step rotate. */
static inline uint32_t rot16(uint32_t x) {
#ifdef __mc68000__
	asm("swap %0" : "+d"(x));
	return x;
#else
	return (x << 16) | (x >> 16);
#endif
}

#define QR(a,b,c,d) \
	x[a] += x[b]; x[d] = rot16(x[d] ^ x[a]); \
	x[c] += x[d]; x[b] = RL(x[b] ^ x[c], 12); \
	x[a] += x[b]; x[d] = RL(x[d] ^ x[a], 8); \
	x[c] += x[d]; x[b] = RL(x[b] ^ x[c], 7);

#define ROUND8 \
	QR(0, 4, 8, 12) QR(1, 5, 9, 13) QR(2, 6, 10, 14) QR(3, 7, 11, 15) \
	QR(0, 5, 10, 15) QR(1, 6, 11, 12) QR(2, 7, 8, 13) QR(3, 4, 9, 14)

void ChaCha20::nextBlock() {
    uint32_t x[16];
    // ChaCha20 counter wraps after 2^32 blocks (~256 GB).
    // On Amiga systems this limit is unreachable in practice.
    ++state[12]; // counter

    x[0]  = state[0];  x[1]  = state[1];
    x[2]  = state[2];  x[3]  = state[3];
    x[4]  = state[4];  x[5]  = state[5];
    x[6]  = state[6];  x[7]  = state[7];
    x[8]  = state[8];  x[9]  = state[9];
    x[10] = state[10]; x[11] = state[11];
    x[12] = state[12]; x[13] = state[13];
    x[14] = state[14]; x[15] = state[15];

    ROUND8 ROUND8 ROUND8 ROUND8 ROUND8
    ROUND8 ROUND8 ROUND8 ROUND8 ROUND8
    for (int i = 0; i < 16; ++i) {
        x[i] += state[i];
    }
    for (int i = 0; i < 16; ++i) {
        stream[i] = le32(x[i]);
    }
    pos = 0;
}

union IB {
    uint8_t* b;
    uint32_t* i;
};

union CIB {
    const uint8_t* b;
    const uint32_t* i;
};

void ChaCha20::chacha(void* out, void const* in, int length) {
	if (length == 0) return;

    IB to;   to.b   = static_cast<uint8_t*>(out);
    CIB from; from.b = static_cast<const uint8_t*>(in);

    // --- Front part: consume leftover keystream bytes if pos != 0 ---
    if (pos != 64) {
        IB s; s.b = (uint8_t*) this->stream + pos;

        int front = MIN(64 - pos, length);
        length -= front;

        for (int j = 0; j < front >> 2; ++j) {
            *to.i++ = *from.i++ ^ *s.i++;
        }
    	front &= 3;
        while (front > 0) {
            *to.b++ = *from.b++ ^ *s.b++;
            --front;
        }

        pos = (int)(s.b - (uint8_t*) this->stream);
        if (length == 0)
        	return;
    }
    // if we reach here: pos == 64

    // --- Full blocks ---
    int fullBlocks = length / 64;
    for (int block = 0; block < fullBlocks; ++block) {
        nextBlock(); // always start fresh block
        IB s; s.b = (uint8_t*) this->stream;

        for (int j = 0; j < 16; ++j) {
            *to.i++ = *from.i++ ^ *s.i++;
        }
    }

    // --- Tail (<64 bytes) ---
	length &= 63;
    if (length > 0) {
        nextBlock();
        IB s; s.b = (uint8_t*) this->stream;

        for (int j = 0; j < length >> 2; ++j) {
            *to.i++ = *from.i++ ^ *s.i++;
        }
        length &= 3;
        while (length > 0) {
            *to.b++ = *from.b++ ^ *s.b++;
            --length;
        }

        pos = (int)(s.b - (uint8_t*) this->stream);
    } else {
    	pos = 64;
    }
}


/* C wrapper alias for the C API. */
asm(".globl _cryptossh_chacha_set_nonce\n"
    "_cryptossh_chacha_set_nonce = __ZN8ChaCha208setNonceEPKvj\n"
    ".globl cryptossh_chacha_set_nonce\n"
    "cryptossh_chacha_set_nonce = __ZN8ChaCha208setNonceEPKvj\n");
