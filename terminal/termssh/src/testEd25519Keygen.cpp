/* ed25519 keygen phase - measures ge_new_keypair_ed25519() */
#include "ed25519perf.h"

int main() {
	uint8_t pk[32], sk[64];
	ge_new_keypair_ed25519(pk, sk);
	return 0;
}
