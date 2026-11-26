/* This file is derived from newlib-1.19.0 arm port. */

#ifndef AARCH64_SETJMP_H_
#define AARCH64_SETJMP_H_

/**
 * Callee-saved registers in musl's aarch64 layout, so an EL1 and an EL0
 * jmp_buf are the same: x19-x30, an unused word, SP, d8-d15.
 * Programs built against this header depend on the size.
 */
#define _JBLEN 22

#ifndef __ASSEMBLER__

#include <stdint.h>

typedef	uint64_t __jmp_buf[_JBLEN];

#endif

#endif /*AARCH64_SETJMP_H_*/
