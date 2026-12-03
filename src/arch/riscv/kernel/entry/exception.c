/**
 * @file
 * @brief
 *
 * @author Aleksey Zhmulin
 * @date 28.07.23
 */

#include <riscv/exception.h>

/* Check that the structure is the correct size and do not contain padding bytes */
static_assert(sizeof(struct excpt_context) == EXCPT_CTX_SIZE, "");

excpt_handler riscv_excpt_table[EXCPT_TABLE_SIZE];
