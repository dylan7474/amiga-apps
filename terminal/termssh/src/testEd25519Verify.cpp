/* ed25519 verify phase - verifies a known good signature vector */
#include "ed25519perf.h"

int main() {
	return ge_verify_ed25519((uint8_t *) perfVecMsg, sizeof(perfVecMsg), perfVecSig, perfVecPk) ? 0 : 10;
}
