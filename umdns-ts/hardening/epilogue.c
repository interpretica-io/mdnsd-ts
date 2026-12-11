/** @file
 * @brief Hardening group epilogue
 * Copyright (C) 2025-2026 Interpretica Unipessoal Lda
 */
#define TE_TEST_NAME "hardening/epilogue"
#include "te_config.h"
#include "tapi_test.h"
int
main(int argc, char **argv)
{
    TEST_START;
    TEST_STEP("Finalize hardening group");
    TEST_SUCCESS;
cleanup:
    TEST_END;
}
