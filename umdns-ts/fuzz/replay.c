/** @file
 * @brief Fuzz Group — libFuzzer+ASan corpus replay, no crash
 *
 * umdns parses unauthenticated mDNS packets and keeps cross-packet cache
 * state that the ubus browse/fetch/hosts methods later walk. Three isolated
 * libFuzzer harnesses, built with AddressSanitizer + UndefinedBehaviorSanitizer,
 * cover that surface:
 *   std  - single packet into dns_handle_packet (parse + cache_answer);
 *   dump - several packets populate the cache, then the ubus dump paths
 *          (cache_dump_records / cache_dump_recursive) walk it;
 *   gc   - packets interleaved with record "aging" and cache_gc_timer, to
 *          exercise the refresh/free path together with the dumps.
 *
 * This audit replays each harness over its saved corpus (-runs=0) on the
 * agent. A clean replay exits 0; any sanitiser report (overflow, UB,
 * use-after-free, leak) aborts with a non-zero code and fails the iteration.
 * The corpus holds the regression inputs from past crashes, so a reintroduced
 * defect is caught here.
 *
 * Copyright (C) 2025-2026 Interpretica Unipessoal Lda
 */
#define TE_TEST_NAME "fuzz/replay"
#include <stdlib.h>
#include <string.h>
#include "te_config.h"
#include "tapi_test.h"
#include "te_mi_log.h"
#include "umdns_ts.h"

int
main(int argc, char **argv)
{
    const char   *harness;
    umdns_ts_ctx  ctx = {.factory = NULL};
    char          bin[320];
    char          corpus[320];
    char          env[320];
    const char   *envv[2];
    const char   *binname;
    const char   *corpusname;
    te_string     out = TE_STRING_INIT;
    int           code = -1;
    double        runs = 0;

    TEST_START;
    TEST_STEP("Parse parameters");
    TEST_GET_STRING_PARAM(harness);     /* std | dump | gc */

    if (strcmp(harness, "std") == 0)       { binname = "fuzz_std";  corpusname = "corpus";   }
    else if (strcmp(harness, "dump") == 0) { binname = "fuzz_dump"; corpusname = "corpus2";  }
    else if (strcmp(harness, "gc") == 0)   { binname = "fuzz_gc";   corpusname = "corpusgc"; }
    else                                   { binname = NULL; corpusname = NULL;
                                             TEST_FAIL("unknown harness '%s'", harness); }

    TEST_STEP("Initialise the agent context");
    CHECK_RC(umdns_ts_ctx_init(&ctx));

    TEST_STEP("Replay the %s corpus under ASan/UBSan (-runs=0)", harness);
    umdns_ts_bin(&ctx, binname, bin, sizeof(bin));
    umdns_ts_bin(&ctx, corpusname, corpus, sizeof(corpus));
    umdns_ts_env(&ctx, env, sizeof(env), envv);
    {
        const char *a[] = { bin, "-runs=0", "-timeout=25", corpus, NULL };
        CHECK_RC(umdns_ts_run_wait(&ctx, a, envv, 170000, &code, &out));
    }

    TEST_STEP("Chart how many corpus units were replayed");
    {
        /* Parse libFuzzer's own 'Done N runs' line for the X count. */
        const char *d = out.ptr ? strstr(out.ptr, "Done ") : NULL;
        if (d != NULL)
            runs = strtod(d + 5, NULL);
    }
    umdns_ts_chart_point("umdns-fuzz", TE_MI_MEAS_PPS, "replayed_units",
                         "umdns corpus units replayed under ASan", runs,
                         TE_MI_MEAS_MULTIPLIER_PLAIN);
    RING("harness=%s exit=%d replayed=%.0f", harness, code, runs);

    TEST_STEP("A clean sanitiser replay must exit 0");
    if (code != 0)
        TEST_VERDICT("sanitiser reported a defect replaying the %s corpus",
                     harness);

    TEST_SUCCESS;
cleanup:
    te_string_free(&out);
    umdns_ts_ctx_fini(&ctx);
    TEST_END;
}
