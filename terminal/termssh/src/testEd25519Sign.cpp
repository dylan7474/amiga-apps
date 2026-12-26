/* ed25519 sign phase - signs with a fixed key and verifies the signature */
#include "ed25519perf.h"

int main() {
	uint8_t sm[64];
	ge_sign_ed25519(sm, perfMsg, sizeof(perfMsg) - 1, perfSecret);
	return ge_verify_ed25519((uint8_t *) perfMsg, sizeof(perfMsg) - 1, sm, perfPk) ? 0 : 10;
}
