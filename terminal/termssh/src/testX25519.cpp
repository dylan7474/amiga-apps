/*
 * x25519 test - RFC 7748 section 6.1 test vector
 *
 * Alice and Bob derive the same shared secret from their private keys
 * and each other's public keys, and the values match the RFC.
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
#include "ed25519.h"
#include "unhexlify.h"

int main() {
	uint8_t alicePriv[32], alicePub[32], alicePubExpected[32];
	uint8_t bobPriv[32], bobPub[32], bobPubExpected[32];
	uint8_t sharedA[32], sharedB[32], expected[32];
	uint8_t base[32] = { 9 };

	unhexlify(alicePriv, "77 07 6D 0A 73 18 A5 7D 3C 16 C1 72 51 B2 66 45 "
			"DF 4C 2F 87 EB C0 99 2A B1 77 FB A5 1D B9 2C 2A");
	unhexlify(alicePubExpected, "85 20 F0 09 89 30 A7 54 74 8B 7D DC B4 3E F7 5A "
			"0D BF 3A 0D 26 38 1A F4 EB A4 A9 8E AA 9B 4E 6A");
	unhexlify(bobPriv, "5D AB 08 7E 62 4A 8A 4B 79 E1 7F 8B 83 80 0E E6 "
			"6F 3B B1 29 26 18 B6 FD 1C 2F 8B 27 FF 88 E0 EB");
	unhexlify(bobPubExpected, "DE 9E DB 7D 7B 7D C1 B4 D3 5B 61 C2 EC E4 35 37 "
			"3F 83 43 C8 5B 78 67 4D AD FC 7E 14 6F 88 2B 4F");
	unhexlify(expected, "4A 5D 9D 5B A4 CE 2D E1 72 8E 3B F4 80 35 0F 25 "
			"E0 7E 21 C9 47 D1 9E 33 76 F0 9B 3C 1E 16 17 42");

	fe_scalarmult_x25519(alicePub, alicePriv, base);
	fe_scalarmult_x25519(bobPub, bobPriv, base);

	if (!assertArrayEquals(alicePubExpected, alicePub, 32)
			|| !assertArrayEquals(bobPubExpected, bobPub, 32))
		return 10;

	fe_scalarmult_x25519(sharedA, alicePriv, bobPub);
	fe_scalarmult_x25519(sharedB, bobPriv, alicePub);

	return assertArrayEquals(expected, sharedA, 32)
			&& assertArrayEquals(expected, sharedB, 32) ? 0 : 10;
}
