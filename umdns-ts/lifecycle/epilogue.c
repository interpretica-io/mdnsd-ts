/** @file
 * @brief Lifecycle group epilogue
 * Copyright (C) 2025-2026 Interpretica Unipessoal Lda
 */
#define TE_TEST_NAME "lifecycle/epilogue"
#include "te_config.h"
#include "tapi_test.h"
int
main(int argc, char **argv)
{
    TEST_START;
    TEST_STEP("Finalize lifecycle group");
    TEST_SUCCESS;
cleanup:
    TEST_END;
}
