/**
 * @file
 * @brief
 *
 * @author Aleksey Zhmulin
 * @date 18.07.25
 */

#ifndef RISCV_ASM_CONTEXT_H_
#define RISCV_ASM_CONTEXT_H_

#include <asm/asm.h>

#define CALLER_SAVED_X_SIZE (REG_SIZE_X * 15)
#define CALLEE_SAVED_X_SIZE (REG_SIZE_X * 12)
#define CALLER_SAVED_F_SIZE (REG_SIZE_F * 20)
#define CALLEE_SAVED_F_SIZE (REG_SIZE_F * 12)

#ifdef __ASSEMBLER__
#include "context_macros.s"
#else
/* Caller-Saved X Registers */
struct caller_saved_x {
	unsigned long a[8];
	unsigned long t[7];
};

/* Callee-Saved X Registers */
struct callee_saved_x {
	unsigned long s[12];
};

/* Caller-Saved F Registers */
struct caller_saved_f {
#if REG_SIZE_F == 4
	float fa[8];
	float ft[12];
#elif REG_SIZE_F == 8
	double fa[8];
	double ft[12];
#endif
};

/* Callee-Saved F Registers */
struct callee_saved_f {
#if REG_SIZE_F == 4
	float fs[12];
#elif REG_SIZE_F == 8
	double fs[12];
#endif
};
#endif /* !__ASSEMBLER__ */

#endif /* RISCV_ASM_CONTEXT_H_ */
