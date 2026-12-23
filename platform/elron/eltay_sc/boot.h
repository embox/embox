#ifndef ELTAY_SC_BOOT_H_
#define ELTAY_SC_BOOT_H_
#include <stdint.h>

struct eltay_sc_boot_context {
	uint64_t fdt, image, entry_el, mpidr;
};
extern struct eltay_sc_boot_context eltay_sc_boot_context;

uintptr_t eltay_sc_uboot_fdt(uintptr_t argv);
void eltay_sc_early(uintptr_t fdt, uint64_t el, uint64_t mpidr, uintptr_t image);
void eltay_sc_boot_poll(void);
void eltay_sc_bootstrap(void);
#endif
