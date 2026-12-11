/** @file
 * @brief umdns-ts suite prologue
 *
 * Resolve the (localhost) Test Agent and its RPC/job factory. The groups
 * drive the sanitiser-instrumented checker and libFuzzer binaries; the
 * prologue only confirms the agent and its job factory come up.
 *
 * Copyright (C) 2025-2026 Interpretica Unipessoal Lda
 */
#define TE_TEST_NAME "prologue"
#include "te_config.h"
#include <stdlib.h>
#include "tapi_test.h"
#include "umdns_ts.h"
int
main(int argc, char **argv)
{
    umdns_ts_ctx ctx = {.factory = NULL};
    TEST_START;
    TEST_STEP("Resolve the Test Agent, RPC server and job factory");
    CHECK_RC(umdns_ts_ctx_init(&ctx));
    RING("umdns-ts agent and job factory are up");
    TEST_SUCCESS;
cleanup:
    umdns_ts_ctx_fini(&ctx);
    TEST_END;
}
