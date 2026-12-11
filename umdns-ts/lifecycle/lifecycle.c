/** @file
 * @brief Lifecycle Group — socket fd reuse and hostname conflict, A/B control
 *
 * The packet fuzzers in this suite stub out sockets, interfaces, reloads and
 * timers, so they cannot reach bugs that depend on the live state of the
 * system over time. This group drives the real, sanitiser-instrumented umdns
 * daemon inside a network namespace through two such time/state scenarios,
 * each with a known-bad control:
 *
 *   scenario=sock_reload (F1): a transient UDP/5353 conflict at bring-up.
 *     umdns closes the socket whose bind() failed but leaves its stale fd in
 *     the shared per-type slot (interface.c interface_init_socket). After the
 *     conflict clears and procd re-adds the interface (ubus set_config), the
 *     success-path guard "if (ufd[type].fd >= 0) return 0" treats the slot as
 *     healthy and never rebinds, so IPv4 mDNS stays dead for good. Observable:
 *     is umdns listening on 0.0.0.0:5353 after the release+reload.
 *
 *   scenario=name_conflict (F2): a single forged mDNS A-record for the host's
 *     own name during the probe window. umdns' STATE_PROBE_END calls
 *     cache_host_is_known() and, on a match, stops announcing forever instead
 *     of renaming (RFC 6762 8.1). Observable: does umdns ever announce its own
 *     A record afterwards.
 *
 * A/B, charted as the observed value:
 *   build=fixed   : the invariant MUST hold (socket present / still announces).
 *   build=control : the current upstream daemon — it MUST violate the
 *                   invariant, proving the audit can see the regression.
 *                   Expected FAILED in TRC.
 *
 * The scenario drivers are the PoC shell scripts in the fixtures dir
 * (UMDNS_TS_POC, default $HOME/aob/umdns-real); each prints METRIC lines this
 * test parses. The scripts use "sudo ip netns" and clean up their namespace.
 *
 * Copyright (C) 2025-2026 Interpretica Unipessoal Lda
 * @author Maxim Menshikov <maxim.menshikov@interpretica.io>
 */
#define TE_TEST_NAME "lifecycle/lifecycle"
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "te_config.h"
#include "tapi_test.h"
#include "te_mi_log.h"
#include "umdns_ts.h"

int
main(int argc, char **argv)
{
    const char   *scenario;
    const char   *build;
    umdns_ts_ctx  ctx = {.factory = NULL};
    const char   *home;
    const char   *poc;
    char          pocdir[256];
    char          script[320];
    char          umdnsbin[320];
    const char   *metric;
    const char   *title;
    const char   *verdict;
    te_string     out = TE_STRING_INIT;
    int           code = -1;
    double        value = -1;

    TEST_START;
    TEST_STEP("Parse parameters");
    TEST_GET_STRING_PARAM(scenario); /* sock_reload | name_conflict */
    TEST_GET_STRING_PARAM(build);    /* fixed | control             */

    TEST_STEP("Initialise the agent context");
    CHECK_RC(umdns_ts_ctx_init(&ctx));

    TEST_STEP("Locate the PoC fixtures (UMDNS_TS_POC)");
    poc = getenv("UMDNS_TS_POC");
    if (poc == NULL || poc[0] == '\0')
    {
        home = getenv("HOME");
        TE_SPRINTF(pocdir, "%s/aob/umdns-real", home != NULL ? home : "/root");
        poc = pocdir;
    }

    if (strcmp(scenario, "sock_reload") == 0)
    {
        TE_SPRINTF(script, "%s/f1_poc.sh", poc);
        metric  = "v4_listening";
        title   = "umdns IPv4 mDNS socket present after port-conflict reload";
        verdict = "IPv4 mDNS socket lost after transient port conflict";
    }
    else if (strcmp(scenario, "name_conflict") == 0)
    {
        TE_SPRINTF(script, "%s/f2_poc.sh", poc);
        metric  = "self_announce";
        title   = "umdns self A-record announcements after a forged conflict";
        verdict = "umdns abandoned its hostname after a forged conflict";
    }
    else
    {
        TEST_FAIL("unknown scenario '%s'", scenario);
    }

    TE_SPRINTF(umdnsbin, "%s/%s", poc,
               strcmp(build, "control") == 0 ? "umdns-asan"
                                             : "umdns-fixed-asan");

    TEST_STEP("Skip unless the fixtures and the sudo/netns capability exist");
    if (access(script, X_OK) != 0 || access(umdnsbin, X_OK) != 0)
        TEST_SKIP("fixtures missing under UMDNS_TS_POC=%s "
                  "(need the PoC scripts and the %s daemon)", poc, build);
    {
        /* The scenarios bring up a real daemon in a throwaway network
         * namespace; absence of passwordless sudo/netns is a capability
         * gap, not a finding (create-ts: absence => TEST_SKIP). */
        const char *probe[] = { "/bin/sh", "-c",
            "sudo -n ip netns list >/dev/null 2>&1", NULL };
        int pc = -1;
        te_string pout = TE_STRING_INIT;
        CHECK_RC(umdns_ts_run_wait(&ctx, probe, NULL, 15000, &pc, &pout));
        te_string_free(&pout);
        if (pc != 0)
            TEST_SKIP("passwordless 'sudo ip netns' is required for the "
                      "lifecycle scenarios (probe exit=%d)", pc);
    }

    TEST_STEP("Run the %s scenario against the %s daemon", scenario, build);
    {
        const char *a[] = { script, umdnsbin, NULL };
        CHECK_RC(umdns_ts_run_wait(&ctx, a, NULL, 120000, &code, &out));
    }
    RING("scenario driver exit=%d", code);

    TEST_STEP("Read the observed value and chart it");
    if (!umdns_ts_metric(&out, metric, &value))
        TEST_VERDICT("scenario driver did not report the '%s' metric", metric);
    umdns_ts_chart_point("umdns-lifecycle", TE_MI_MEAS_PPS, metric, title,
                         value, TE_MI_MEAS_MULTIPLIER_PLAIN);
    RING("scenario=%s build=%s %s=%.0f", scenario, build, metric, value);

    TEST_STEP("Assert the lifecycle invariant");
    if (value < 1)
        TEST_VERDICT("%s", verdict);

    TEST_SUCCESS;
cleanup:
    te_string_free(&out);
    umdns_ts_ctx_fini(&ctx);
    TEST_END;
}
