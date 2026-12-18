/**
 * @file
 * @brief
 *
 * @author Aleksey Zhmulin
 * @date 04.08.25
 */

#include <asm/asm.h>
#include <asm/csr.h>
#include <asm/context.h>
#include <riscv/exception.h>
#include <riscv/smode.h>
#include <util/binalign.h>

#include <framework/mod/options.h>

#define TVEC_ALIGNMENT OPTION_GET(NUMBER, tvec_alignment)
#define SAVE_FPU_REGS  OPTION_GET(BOOLEAN, save_fpu_regs)

/* The stack pointer must always be 16-byte aligned when a function is entered */
#define __context_size binalign_bound(EXCPT_CTX_SIZE, 16)

.section .text
.global riscv_trap_handler

.align TVEC_ALIGNMENT
riscv_trap_handler:
	/* Allocate stack space for context */
	addi    sp, sp, -__context_size

	/* Store caller-saved X registers */
	store_caller_saved_x base=sp, offset=EXCPT_CTX_X_OFFSET

	/* Store ra register */
	REG_S   ra, EXCPT_CTX_RA_OFFSET(sp)

	/* Store [m|s]status, [m|s]cause and [m|s]epc registers */
	csrr    t0, CSR_STATUS
	csrr    t1, CSR_CAUSE
	csrr    t2, CSR_EPC
	REG_S   t0, EXCPT_CTX_STATUS_OFFSET(sp)
	REG_S   t1, EXCPT_CTX_CAUSE_OFFSET(sp)
	REG_S   t2, EXCPT_CTX_EPC_OFFSET(sp)
#if SAVE_FPU_REGS
#ifdef __riscv_f
	/* Check if [m|s]status.FS is Clean or Dirty */
	lui     t4, (CSR_STATUS_FS_USED >> 12)
	and     t5, t0, t4
	beqz    t5, 1f

	/* Store caller-saved F registers */
	store_caller_saved_f base=sp, offset=EXCPT_CTX_F_OFFSET

	/* [m|s]status.FS = Clean */
	lui     t4, ((CSR_STATUS_FS_DIRTY ^ CSR_STATUS_FS_CLEAN) >> 12)
	csrc    CSR_STATUS, t4
1:
#endif /* __riscv_f */
#endif /* SAVE_FPU_REGS */

	/* Check [m|s]cause.INT bit (MSB) */
	blt     t1, zero, 2f

	/* Exception handling */
	/* Store sp register */
	addi    t3, sp, __context_size
	REG_S   t3, EXCPT_CTX_SP_OFFSET(sp)

	mv      a0, sp
	call    riscv_exception_handler
	j       riscv_trap_exit
2:
	/* Interrupt handling */
	call    riscv_interrupt_handler

riscv_trap_exit:
	/* Load [m|s]status, [m|s]cause and [m|s]epc registers */
	REG_L   t0, EXCPT_CTX_STATUS_OFFSET(sp)
	REG_L   t1, EXCPT_CTX_CAUSE_OFFSET(sp)
	REG_L   t2, EXCPT_CTX_EPC_OFFSET(sp)
	csrrw   t3, CSR_STATUS, t0
	csrw    CSR_CAUSE, t1
	csrw    CSR_EPC, t2

#if SAVE_FPU_REGS
#ifdef __riscv_f
	/* Check if (old FS == Dirty) and (new FS == Dirty) */
	lui     t4, (CSR_STATUS_FS_DIRTY >> 12)
	and     t5, t0, t3
	and     t5, t5, t4
	xor     t5, t5, t4
	bnez    t5, 3f

	/* Load caller-saved F registers */
	load_caller_saved_f base=sp, offset=EXCPT_CTX_F_OFFSET
3:
#endif /* __riscv_f */
#endif /* SAVE_FPU_REGS */

	/* Load ra register */
	REG_L   ra, EXCPT_CTX_RA_OFFSET(sp)

	/* Load caller-saved X registers */
	load_caller_saved_x base=sp, offset=EXCPT_CTX_X_OFFSET

	/* Restore stack pointer */
	addi    sp, sp, __context_size

	/* Return from exception/interrupt */
#if RISCV_SMODE
	sret
#else
	mret
#endif
