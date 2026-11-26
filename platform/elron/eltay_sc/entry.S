#include <hal/reg.h>

.section .bootcode, "ax", %progbits
.global eltay_sc_boot_start
.global eltay_sc_entry
.global aarch64_reset_handler
.set aarch64_reset_handler, eltay_sc_entry

eltay_sc_boot_start:
eltay_sc_entry:
	msr     daifset, #(DAIF_D_imm | DAIF_A_imm | DAIF_I_imm | DAIF_F_imm)
	mov     x20, x0
	mrs     x21, CurrentEL
	adr     x23, eltay_sc_boot_start
	cmp     x21, #4
	b.eq    1f
	cmp     x21, #8
	b.ne    eltay_halt
1:
	msr     spsel, #1
	ldr     x9, =_stack_top
	mov     sp, x9
	/* U-Boot go supplies argv in x1. Firmware supplies the FDT in x0. */
	cmp     x20, #2
	b.ne    2f
	mov     x0, x1
	bl      eltay_sc_uboot_fdt
	mov     x20, x0
2:
	cmp     x21, #4
	b.eq    eltay_el1

	dsb     sy
	mrs     x0, sctlr_el2
	bl      flush_cache_if_mmu_on
	msr     sctlr_el2, xzr
	isb
	mov     x0, #HCR_EL2_RW
	msr     hcr_el2, x0
	msr     sctlr_el1, xzr
	msr     hstr_el2, xzr
	msr     cptr_el2, xzr
	msr     vttbr_el2, xzr
	mov     x0, #(SPSR_ELn_D | SPSR_ELn_A | SPSR_ELn_I | SPSR_ELn_F | SPSR_ELn_M_EL1h)
	msr     spsr_el2, x0
	mrs     x0, cnthctl_el2
	orr     x0, x0, #(CNTHCTL_EL2_EL1PCTEN | CNTHCTL_EL2_EL1PCEN)
	msr     cnthctl_el2, x0
	adr     x0, eltay_el1
	msr     elr_el2, x0
	isb
	eret

eltay_el1:
	msr     spsel, #1
	ldr     x0, =_stack_top
	mov     sp, x0
	dsb     sy
	mrs     x0, sctlr_el1
	bl      flush_cache_if_mmu_on
	msr     sctlr_el1, xzr
	isb
	adr     x0, aarch64_kernel_vectors
	msr     vbar_el1, x0
	msr     tpidr_el1, xzr
	msr     daifclr, #DAIF_A_imm
	mov     x0, #(0x3 << 20)
	msr     cpacr_el1, x0
	isb
	mrs     x22, mpidr_el1
	mov     x0, x20
	lsr     x1, x21, #2
	mov     x2, x22
	mov     x3, x23
	bl      eltay_sc_early

	/* The board requires identity-loaded .data and services its watchdog here. */
	ldr     x24, =_bss_vma
	ldr     x25, =_bss_len
	cbz     x25, eltay_bss_done
eltay_bss_loop:
	str     xzr, [x24], #8
	tst     x24, #0xffff
	b.ne    3f
	bl      eltay_sc_boot_poll
3:
	subs    x25, x25, #8
	b.gt    eltay_bss_loop
eltay_bss_done:
	ldr     x9, =eltay_sc_boot_context
	stp     x20, x23, [x9]
	lsr     x21, x21, #2
	stp     x21, x22, [x9, #16]
	bl      eltay_sc_bootstrap
	bl      kernel_start
eltay_halt:
	wfe
	b       eltay_halt

flush_cache_if_mmu_on:
	/* Preserve cached kernel contents before disabling translation. */
	mov     x19, lr
	mov     x22, x0
	/* M and C require separate logical immediates. */
	tst     x22, SCTLR_ELn_M
	bne     1f
	tst     x22, SCTLR_ELn_C
	beq     0f
1:

	/* Clean the identity-mapped image before invalidation. */
	ldr     x0, =_data_lma
	ldr     x1, =_data_len
	bl      dcache_flush

	ldr     x0, =_rodata_lma
	ldr     x1, =_rodata_len
	bl      dcache_flush

	ldr     x0, =_text_lma
	ldr     x1, =_text_len
	bl      dcache_flush

	/* Invalidate firmware lines before building the page tables. */
	bl      dcache_inval_all_sw
	ic      iallu
	dsb     sy
	isb
0:
	ret     x19

/* Set/way invalidation covers unknown firmware addresses and both CCSIDR layouts. */
dcache_inval_all_sw:
	dsb     sy
	mrs     x10, clidr_el1
	ubfx    x11, x10, #24, #3       /* LoC */
	cbz     x11, 9f
	mov     x15, lr
	mrs     x16, id_aa64mmfr2_el1
	ubfx    x16, x16, #20, #4       /* FEAT_CCIDX */
	mov     x0, #0
2:
	add     x12, x0, x0, lsl #1
	lsr     x12, x10, x12
	and     x12, x12, #7            /* cache type at this level */
	cmp     x12, #2
	b.lt    8f                      /* no data or unified cache here */
	lsl     x12, x0, #1
	msr     csselr_el1, x12
	isb
	mrs     x6, ccsidr_el1
	ubfx    x2, x6, #0, #3          /* log2(line length) - 4 */
	cbz     x16, 3f
	ubfx    x3, x6, #3, #21         /* associativity, CCIDX */
	ubfx    x4, x6, #32, #24        /* sets, CCIDX */
	b       4f
3:
	ubfx    x3, x6, #3, #10         /* associativity */
	ubfx    x4, x6, #13, #15        /* sets */
4:
	add     x2, x2, #4
	clz     w5, w3
5:
	mov     x6, x3
6:
	lsl     x7, x6, x5
	orr     x9, x12, x7
	lsl     x7, x4, x2
	orr     x9, x9, x7
	dc      isw, x9
	subs    x6, x6, #1
	b.ge    6b
	subs    x4, x4, #1
	b.ge    5b
8:
	add     x0, x0, #1
	cmp     x11, x0
	b.gt    2b
	mov     x0, #0
	msr     csselr_el1, x0
	dsb     sy
	isb
	mov     lr, x15
9:
	ret
