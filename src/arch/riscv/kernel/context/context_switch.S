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
#include <hal/context.h>

.section .text
.global context_switch

.align 2
context_switch:
	/* Store callee-saved X registers */
	store_callee_saved_x base=a0, offset=__CTX_XS_OFFSET

	/* Store ra and sp registers */
	REG_S   ra, __CTX_RA_OFFSET(a0)
	REG_S   sp, __CTX_SP_OFFSET(a0)

	/* Store [m|s]status register */
	csrr    t0, CSR_STATUS
	REG_S   t0, __CTX_STATUS_OFFSET(a0)

#ifdef __riscv_f
	/* Check if [m|s]status.FS is Clean or Dirty */
	lui     t1, (CSR_STATUS_FS_USED >> 12)
	and     t0, t0, t1
	beqz    t0, 1f

	/* Store fcsr register */
	frcsr   t0
	sw      t0, __CTX_FCSR_OFFSET(a0)

	/* Store all F registers */
	store_caller_saved_f base=a0, offset=__CTX_FT_OFFSET
	store_callee_saved_f base=a0, offset=__CTX_FS_OFFSET
1:
#endif

	/* Load [m|s]status register */
	REG_L   t0, __CTX_STATUS_OFFSET(a1)
	csrw    CSR_STATUS, t0

#ifdef __riscv_f
	/* Check if [m|s]status.FS is Clean or Dirty */
	and     t0, t0, t1
	beqz    t0, 2f

	/* Load all F registers */
	load_caller_saved_f base=a1, offset=__CTX_FT_OFFSET
	load_callee_saved_f base=a1, offset=__CTX_FS_OFFSET

	/* Load fcsr register */
	lw      t0, __CTX_FCSR_OFFSET(a1)
	fscsr   t0

	/* [m|s]status.FS = Dirty */
	lui     t1, (CSR_STATUS_FS_DIRTY >> 12)
	csrs    CSR_STATUS, t1
2:
#endif

	/* Load ra and sp registers */
	REG_L   ra, __CTX_RA_OFFSET(a1)
	REG_L   sp, __CTX_SP_OFFSET(a1)

	/* Load callee-saved X registers */
	load_callee_saved_x base=a1, offset=__CTX_XS_OFFSET

	ret
