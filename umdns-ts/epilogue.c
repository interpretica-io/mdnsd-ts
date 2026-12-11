/** @file
 * @brief umdns-ts suite epilogue
 *
 * Copyright (C) 2025-2026 Interpretica Unipessoal Lda
 */
#define TE_TEST_NAME "epilogue"
#include "te_config.h"
#include "tapi_test.h"

int
main(int argc, char **argv)
{
    TEST_START;
    TEST_STEP("Finalize umdns-ts execution");
    TEST_SUCCESS;
cleanup:
    TEST_END;
}
