/**
 * @file
 * @brief
 *
 * @author Aleksey Zhmulin
 * @date 28.07.23
 */

#ifndef RICSV_KERNEL_ENTRY_H_
#define RICSV_KERNEL_ENTRY_H_

#include <assert.h>

#include <asm/context.h>
#include <util/binalign.h>

struct excpt_context {
	struct caller_saved_regs r;
	struct callee_saved_regs r2;
	unsigned long status;
	unsigned long epc;
	unsigned long ra;
	unsigned long sp;
#if defined(__EMBOX_PLATFORM__esp32c5__)
	unsigned long cause;
#endif
};

/* XXX */
static_assert(sizeof(struct excpt_context) == CALLER_SAVED_REGS_SIZE + CALLEE_SAVED_REGS_SIZE + REG_SIZE_X * 4,
    "error: Invalid sizeof(struct excpt_context)");

typedef void (*excpt_handler)(struct excpt_context *ctx);

extern excpt_handler riscv_excpt_table[0x10] __attribute__((weak));

#endif /* RICSV_KERNEL_ENTRY_H_ */
