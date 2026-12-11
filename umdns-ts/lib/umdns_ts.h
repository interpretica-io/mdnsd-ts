/** @file
 * @brief umdns-ts shared helpers
 *
 * Engine-side helpers shared by every umdns-ts group. A test is a pure TE
 * orchestrator: it runs a prebuilt, sanitiser-instrumented umdns checker or
 * libFuzzer harness on the (localhost) Test Agent through @ref tapi_job, reads
 * back the exit code and the captured output, asserts on it, and turns the
 * numbers into native TE MI line-graphs.
 *
 * Copyright (C) 2025-2026 Interpretica Unipessoal Lda
 * @author Maxim Menshikov <maxim.menshikov@interpretica.io>
 */
#ifndef __UMDNS_TS_H__
#define __UMDNS_TS_H__
#include "te_defs.h"
#include "te_errno.h"
#include "te_string.h"
#include "te_mi_log.h"
#include "rcf_rpc.h"
#include "tapi_job.h"
#ifdef __cplusplus
extern "C" {
#endif

/** Per-test context: the agent, its RPC server and job factory. */
typedef struct umdns_ts_ctx {
    char                 ta[RCF_MAX_NAME];  /**< resolved Test Agent name     */
    rcf_rpc_server      *rpcs;              /**< RPC server on the agent      */
    tapi_job_factory_t  *factory;           /**< job factory over @c rpcs     */
    char                 build[256];        /**< dir with the checker binaries*/
    char                 libs[256];         /**< LD_LIBRARY_PATH for them     */
} umdns_ts_ctx;

/** Resolve the localhost Test Agent, create an RPC server and a job factory. */
extern te_errno umdns_ts_ctx_init(umdns_ts_ctx *ctx);
/** Release the RPC server and job factory. */
extern void umdns_ts_ctx_fini(umdns_ts_ctx *ctx);

/** Absolute path of binary @p name in the build dir, into @p buf. */
extern void umdns_ts_bin(const umdns_ts_ctx *ctx, const char *name,
                         char *buf, size_t size);
/** Build the LD_LIBRARY_PATH=<libs> environment vector (env[0..1]). */
extern void umdns_ts_env(const umdns_ts_ctx *ctx, char *buf, size_t size,
                         const char *env[2]);

/**
 * Run a program on the agent to completion.
 *
 * @param ctx         context
 * @param argv        NULL-terminated argv (argv[0] is the program path)
 * @param env         NULL-terminated environment, or NULL
 * @param timeout_ms  wait timeout (< 0 => a generous default)
 * @param exit_code   filled with the exit code (-1 if signalled/unknown)
 * @param output      combined stdout+stderr, appended (caller inits/frees)
 */
extern te_errno umdns_ts_run_wait(umdns_ts_ctx *ctx, const char *const argv[],
                                  const char *const env[], int timeout_ms,
                                  int *exit_code, te_string *output);

/**
 * Parse a "METRIC <key> <number>" line out of captured output.
 *
 * @return TRUE and set @p value if found, FALSE otherwise.
 */
extern te_bool umdns_ts_metric(const te_string *output, const char *key,
                               double *value);

/**
 * Emit a single-point MI line-graph for one value, using the measurement's
 * sequence number as the X axis (TE_MI_GRAPH_AUTO_SEQNO).
 */
extern void umdns_ts_chart_point(const char *tool, te_mi_meas_type type,
                                 const char *name, const char *title,
                                 double value,
                                 te_mi_meas_multiplier multiplier);
#ifdef __cplusplus
}
#endif
#endif /* __UMDNS_TS_H__ */
