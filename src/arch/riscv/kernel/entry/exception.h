/**
 * @file
 * @brief
 *
 * @author Aleksey Zhmulin
 * @date 28.07.23
 */

#ifndef RICSV_KERNEL_ENTRY_H_
#define RICSV_KERNEL_ENTRY_H_

#include <asm/asm.h>

#define EXCPT_CTX_SIZE \
	(CALLER_SAVED_F_SIZE + CALLER_SAVED_X_SIZE + REG_SIZE_X * 5)

#define EXCPT_CTX_F_OFFSET      0
#define EXCPT_CTX_X_OFFSET      (EXCPT_CTX_F_OFFSET + CALLER_SAVED_F_SIZE)
#define EXCPT_CTX_STATUS_OFFSET (EXCPT_CTX_X_OFFSET + CALLER_SAVED_X_SIZE)
#define EXCPT_CTX_CAUSE_OFFSET  (EXCPT_CTX_STATUS_OFFSET + REG_SIZE_X)
#define EXCPT_CTX_EPC_OFFSET    (EXCPT_CTX_CAUSE_OFFSET + REG_SIZE_X)
#define EXCPT_CTX_RA_OFFSET     (EXCPT_CTX_EPC_OFFSET + REG_SIZE_X)
#define EXCPT_CTX_SP_OFFSET     (EXCPT_CTX_RA_OFFSET + REG_SIZE_X)

#ifndef __ASSEMBLER__

#define EXCPT_TABLE_SIZE 0x10

#include <assert.h>

#include <asm/context.h>

struct excpt_context {
	struct caller_saved_f f;
	struct caller_saved_x x;
	unsigned long status;
	unsigned long cause;
	unsigned long epc;
	unsigned long ra;
	unsigned long sp;
};

typedef void (*excpt_handler)(struct excpt_context *ctx);

extern excpt_handler riscv_excpt_table[EXCPT_TABLE_SIZE];

#endif /* !__ASSEMBLER__ */

#endif /* RICSV_KERNEL_ENTRY_H_ */
