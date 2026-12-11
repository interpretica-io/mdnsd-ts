/** @file
 * @brief Hardening Group — cache TTL clamp and size bound, A/B control
 *
 * mDNS answers are unsolicited and unauthenticated: any host on the segment
 * can spray responses for an unbounded number of names, each with an
 * arbitrarily large TTL. umdns bounds this with two guards in cache_answer():
 * a TTL clamp to CACHE_TTL_MAX and a cache record cap at cache_entries_max.
 * Static review and ~5.1M sanitiser fuzz iterations found no memory-safety
 * defect, so this audit guards those two anti-exhaustion invariants.
 *
 * It runs a sanitiser-built checker on the agent that injects a hostile TTL
 * (0xFFFFFFFF) and floods 6000 unique records, then reports the stored TTL
 * and the final record count.
 *
 * A/B, charted as the stored value against its cap:
 *   build=hardened : the invariant MUST hold (stored TTL <= cap; count <= cap).
 *   build=control  : the same checker linked against umdns with the guard
 *                    removed -- it MUST violate the invariant, which proves
 *                    the audit can see the regression. Expected FAILED in TRC.
 *
 * Copyright (C) 2025-2026 Interpretica Unipessoal Lda
 */
#define TE_TEST_NAME "hardening/invariant"
#include <stdlib.h>
#include <string.h>
#include "te_config.h"
#include "tapi_test.h"
#include "te_mi_log.h"
#include "umdns_ts.h"

int
main(int argc, char **argv)
{
    const char   *build;
    const char   *inv;
    umdns_ts_ctx  ctx = {.factory = NULL};
    char          bin[320];
    char          env[320];
    const char   *envv[2];
    te_string     out = TE_STRING_INIT;
    int           code = -1;
    double        value = 0, cap = 0;

    TEST_START;
    TEST_STEP("Parse parameters");
    TEST_GET_STRING_PARAM(build);   /* hardened | control */
    TEST_GET_STRING_PARAM(inv);     /* ttl | bound        */

    TEST_STEP("Initialise the agent context");
    CHECK_RC(umdns_ts_ctx_init(&ctx));

    TEST_STEP("Run the %s invariant checker (%s build)", inv, build);
    umdns_ts_bin(&ctx, strcmp(build, "control") == 0 ? "inv_check_weak"
                                                      : "inv_check",
                 bin, sizeof(bin));
    umdns_ts_env(&ctx, env, sizeof(env), envv);
    {
        const char *a[] = { bin, inv, NULL };
        CHECK_RC(umdns_ts_run_wait(&ctx, a, envv, 120000, &code, &out));
    }
    RING("checker exit=%d", code);

    TEST_STEP("Read the measured values and chart them");
    if (strcmp(inv, "ttl") == 0)
    {
        if (!umdns_ts_metric(&out, "stored_ttl", &value) ||
            !umdns_ts_metric(&out, "ttl_max", &cap))
            TEST_VERDICT("checker did not report the TTL metrics");
        umdns_ts_chart_point("umdns-hardening", TE_MI_MEAS_PPS, "stored_ttl",
                             "umdns stored TTL vs clamp (s)", value,
                             TE_MI_MEAS_MULTIPLIER_PLAIN);
    }
    else if (strcmp(inv, "bound") == 0)
    {
        if (!umdns_ts_metric(&out, "cache_count", &value) ||
            !umdns_ts_metric(&out, "cache_max", &cap))
            TEST_VERDICT("checker did not report the cache metrics");
        umdns_ts_chart_point("umdns-hardening", TE_MI_MEAS_PPS, "cache_count",
                             "umdns cache record count vs bound", value,
                             TE_MI_MEAS_MULTIPLIER_PLAIN);
    }
    else
    {
        TEST_FAIL("unknown invariant '%s'", inv);
    }
    RING("build=%s inv=%s measured=%.0f cap=%.0f", build, inv, value, cap);

    TEST_STEP("Assert the invariant");
    if (value > cap)
    {
        if (strcmp(inv, "ttl") == 0)
            TEST_VERDICT("cache TTL clamp invariant violated");
        else
            TEST_VERDICT("cache size bound invariant violated");
    }

    TEST_SUCCESS;
cleanup:
    te_string_free(&out);
    umdns_ts_ctx_fini(&ctx);
    TEST_END;
}
