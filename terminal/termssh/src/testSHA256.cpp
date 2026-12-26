/*
 * crypto SHA-256 test harness
 * Copyright (C) 2024-2025  Stefan Franke <stefan@franke.ms>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version (GPLv3+).
 *
 * ----------------------------------------------------------------------
 * Project: crypto
 * Module: SHA-256 test
 *
 * Purpose:
 *  - Provide unit tests for the SHA-256 implementation
 *  - Verify correctness against the FIPS 180-4 test vectors:
 *      * empty input
 *      * "abc"
 *      * "abcdbcdecdef...nopq"
 *      * "abcdefghbcdefghi...nopqrstu"
 *      * one million 'a'
 *
 * Notes:
 *  - SHA-256 produces a 256-bit (32-byte) digest
 *  - Returns 0 on success, non-zero on failure
 * ----------------------------------------------------------------------
 */
#ifdef __AMIGA__
#include <proto/dos.h>
#include <amistdio.h>
#else
#include <stdio.h>
#endif
#include <stdint.h>
#include <string.h>

#include "test.h"
#include "sha256.h"
#include "unhexlify.h"

int testSHA256_0() {
	puts("testSHA256_0");
	SHA256 sha256;
	unsigned char expected[32];
	unhexlify(expected, "e3b0c44298fc1c14 9afbf4c8996fb924 27ae41e4649b934c a495991b7852b855");
	unsigned char result[32];
	sha256.update("", 0);
	sha256.digest(result);
	return assertArrayEquals(expected, result, 32);
}

int testSHA256_1() {
	puts("testSHA256_1");
	SHA256 sha256;
	unsigned char expected[32];
	unhexlify(expected, "ba7816bf8f01cfea 414140de5dae2223 b00361a396177a9c b410ff61f20015ad");
	unsigned char result[32];
	sha256.update("abc", 3);
	sha256.digest(result);
	return assertArrayEquals(expected, result, 32);
}

int testSHA256_2() {
	puts("testSHA256_2");
	SHA256 sha256;
	char const *txt = "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";
	unsigned char expected[32];
	unhexlify(expected, "248d6a61d20638b8 e5c026930c3e6039 a33ce45964ff2167 f6ecedd419db06c1");
	unsigned char result[32];
	sha256.update(txt, strlen(txt));
	sha256.digest(result);
	return assertArrayEquals(expected, result, 32);
}

int testSHA256_3() {
	puts("testSHA256_3");
	SHA256 sha256;
	char const *txt = "abcdefghbcdefghicdefghijdefghijkefghijklfghijklmghijklmnhijklmnoijklmnopjklmnopqklmnopqrlmnopqrsmnopqrstnopqrstu";
	unsigned char expected[32];
	unhexlify(expected, "cf5b16a778af8380 036ce59e7b049237 0b249b11e8f07a51 afac45037afee9d1");
	unsigned char result[32];
	sha256.update(txt, strlen(txt));
	sha256.digest(result);
	return assertArrayEquals(expected, result, 32);
}

int testSHA256_4() {
	puts("testSHA256_4");
	SHA256 sha256;
	unsigned char expected[32];
	unhexlify(expected, "cdc76e5c9914fb92 81a1c7e284d73e67 f1809a48a497200e 046d39ccc7112cd0");
	unsigned char chunk[1000];
	memset(chunk, 'a', sizeof(chunk));
	for (int i = 0; i < 1000; ++i)
		sha256.update(chunk, sizeof(chunk));
	unsigned char result[32];
	sha256.digest(result);
	return assertArrayEquals(expected, result, 32);
}

int main() {
	return testSHA256_0() & testSHA256_1() & testSHA256_2() & testSHA256_3() & testSHA256_4() ? 0 : 10;
}
