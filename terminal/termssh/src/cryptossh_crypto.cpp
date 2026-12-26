/*
 * bebbossh - C API implementation for libcryptossh.library
 *
 * See cryptossh_crypto.h.  Everything here runs inside the library, where
 * A4 points at the library's data segment.
 */
#include <stdint.h>

#include "bc.h"
#include "aes.h"
#include "gcm.h"
#include "chacha20.h"
#include "chacha20poly1305.h"
#include "cryptossh_crypto.h"

extern "C" {

cryptossh_bc cryptossh_aes_create(void) {
	return (cryptossh_bc) new AES();
}

cryptossh_aead cryptossh_gcm_create(cryptossh_bc bc) {
	return (cryptossh_aead) new GCM((BlockCipher *) bc);
}

cryptossh_aead cryptossh_chacha20poly1305_create(void) {
	return (cryptossh_aead) new ChaCha20Poly1305_SSH2();
}

cryptossh_chacha cryptossh_chacha20_create(void) {
	return (cryptossh_chacha) new ChaCha20();
}

void cryptossh_aead_destroy(cryptossh_aead aead) {
	delete (AeadBlockCipher *) aead;
}

void cryptossh_bc_destroy(cryptossh_bc bc) {
	delete (BlockCipher *) bc;
}

void cryptossh_chacha_destroy(cryptossh_chacha chacha) {
	delete (ChaCha20 *) chacha;
}

int cryptossh_aead_set_key(cryptossh_aead aead, void const * key,
		unsigned keylen, int rw) {
	return ((AeadBlockCipher *) aead)->setKey(key, keylen, rw != 0);
}

void cryptossh_aead_init(cryptossh_aead aead, void const * nonce,
		int nonceLen) {
	((AeadBlockCipher *) aead)->init(nonce, nonceLen);
}

void cryptossh_aead_update_hash(cryptossh_aead aead, void const * aad,
		int len) {
	((AeadBlockCipher *) aead)->updateHash(aad, len);
}

void cryptossh_aead_encrypt(cryptossh_aead aead, void * cipherText,
		void const * clearText, int length) {
	((AeadBlockCipher *) aead)->encrypt(cipherText, clearText, length);
}

void cryptossh_aead_decrypt(cryptossh_aead aead, void * clearText,
		void const * cipherText, int length) {
	((AeadBlockCipher *) aead)->decrypt(clearText, cipherText, length);
}

void cryptossh_aead_calc_hash(cryptossh_aead aead, void * to) {
	((AeadBlockCipher *) aead)->calcHash(to);
}

int cryptossh_bc_set_key(cryptossh_bc bc, void const * key,
		unsigned keylen, int rw) {
	return ((BlockCipher *) bc)->setKey(key, keylen, rw != 0);
}

int cryptossh_chacha_set_key(cryptossh_chacha chacha, void const * key,
		unsigned keylen, int rw) {
	return ((ChaCha20 *) chacha)->setKey(key, keylen, rw != 0);
}


#ifndef __AMIGA__
void cryptossh_chacha_set_nonce(cryptossh_chacha chacha, void const * nonce,
		unsigned nonceLen) {
	((ChaCha20 *)chacha)->setNonce(nonce, nonceLen);
}
#endif

void cryptossh_chacha_zero_counter(cryptossh_chacha chacha) {
	((ChaCha20 *) chacha)->zeroCounter();
}

void cryptossh_chacha_chacha(cryptossh_chacha chacha, void * to,
		void const * from, int len) {
	((ChaCha20 *) chacha)->chacha(to, from, len);
}

} // extern "C"
