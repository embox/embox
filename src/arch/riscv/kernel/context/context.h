/**
 * @file
 * @brief
 *
 * @date 21.01.2020
 * @author Nastya Nizharadze
 */

#ifndef ARCH_RISCV_CONTEXT_H_
#define ARCH_RISCV_CONTEXT_H_

#include <asm/asm.h>

#define __CTX_FT_OFFSET     0
#define __CTX_FS_OFFSET     (__CTX_FT_OFFSET + CALLER_SAVED_F_SIZE)
#define __CTX_XS_OFFSET     (__CTX_FS_OFFSET + CALLEE_SAVED_F_SIZE)
#define __CTX_STATUS_OFFSET (__CTX_XS_OFFSET + CALLEE_SAVED_X_SIZE)
#define __CTX_RA_OFFSET     (__CTX_STATUS_OFFSET + REG_SIZE_X)
#define __CTX_SP_OFFSET     (__CTX_RA_OFFSET + REG_SIZE_X)
#define __CTX_FCSR_OFFSET   (__CTX_SP_OFFSET + REG_SIZE_X)

#ifndef __ASSEMBLER__
#include <assert.h>
#include <stdint.h>

#include <asm/context.h>

struct context {
	struct caller_saved_f ft;
	struct callee_saved_f fs;
	struct callee_saved_x xs;
	unsigned long status;
	unsigned long ra;
	unsigned long sp;
#ifdef __riscv_f
	uint32_t fcsr;
#endif
};

#endif /* !__ASSEMBLER__ */

#endif /* ARCH_RISCV_CONTEXT_H_ */
