/*
 * bebbossh - C API for the crypto objects in libcryptossh.library
 *
 * The C++ objects live inside the baserel shared library.  Calling their
 * virtual methods directly from an executable leaves A4 pointing at the
 * executable's data segment, so all construction, destruction and virtual
 * dispatch must happen inside the library.  These wrappers are ordinary C
 * exports and therefore enter the library through the normal A4-setting
 * stubs.
 */
#ifndef __CRYPTOSSH_CRYPTO_H__
#define __CRYPTOSSH_CRYPTO_H__

#ifdef __cplusplus
extern "C" {
#endif

typedef void * cryptossh_aead;
typedef void * cryptossh_bc;
typedef void * cryptossh_chacha;

/* Construction / destruction. */
cryptossh_bc cryptossh_aes_create(void);
cryptossh_aead cryptossh_gcm_create(cryptossh_bc bc);
cryptossh_aead cryptossh_chacha20poly1305_create(void);
cryptossh_chacha cryptossh_chacha20_create(void);

void cryptossh_aead_destroy(cryptossh_aead aead);
void cryptossh_bc_destroy(cryptossh_bc bc);
void cryptossh_chacha_destroy(cryptossh_chacha chacha);

/* AeadBlockCipher */
int cryptossh_aead_set_key(cryptossh_aead aead, void const * key,
		unsigned keylen, int rw);
void cryptossh_aead_init(cryptossh_aead aead, void const * nonce, int nonceLen);
void cryptossh_aead_update_hash(cryptossh_aead aead, void const * aad, int len);
void cryptossh_aead_encrypt(cryptossh_aead aead, void * cipherText,
		void const * clearText, int length);
void cryptossh_aead_decrypt(cryptossh_aead aead, void * clearText,
		void const * cipherText, int length);
void cryptossh_aead_calc_hash(cryptossh_aead aead, void * to);

/* BlockCipher */
int cryptossh_bc_set_key(cryptossh_bc bc, void const * key,
		unsigned keylen, int rw);

/* ChaCha20 counter cipher */
int cryptossh_chacha_set_key(cryptossh_chacha chacha, void const * key,
		unsigned keylen, int rw);
void cryptossh_chacha_set_nonce(cryptossh_chacha chacha, void const * nonce,
		unsigned nonceLen);
void cryptossh_chacha_zero_counter(cryptossh_chacha chacha);
void cryptossh_chacha_chacha(cryptossh_chacha chacha, void * to,
		void const * from, int len);

#ifdef __cplusplus
}
#endif

#endif /* __CRYPTOSSH_CRYPTO_H__ */
