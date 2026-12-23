#include <stddef.h>
#include <stdint.h>

#include <drivers/eltay_sc.h>
#include <framework/mod/options.h>
#include <hal/cache.h>
#include <hal/mmu.h>

#include "boot.h"
#include "fdt.h"

#define UART_BASE  OPTION_GET(NUMBER, uart_base)
#define PL011      OPTION_GET(NUMBER, pl011)
#define COUNTER_HZ OPTION_GET(NUMBER, counter_hz)
#define GIB        (1ULL << 30)
#define BLOCK      (1ULL << 21)

extern char _ram_base[], _ram_size[], _reserve_end[], _data_vma[], _data_lma[];
/* Identity-loaded .data survives the reset handler's BSS clearing. */
struct mcom03_wdt eltay_watchdog = {.failed = 1};
struct eltay_sc_boot_context eltay_sc_boot_context;
static unsigned char boot_fdt[0x200000] __attribute__((aligned(8)));
static size_t boot_fdt_size;

const void *eltay_boot_fdt(size_t *size) {
	*size = boot_fdt_size;
	return boot_fdt;
}

uint64_t ns16550_clock_us(void) {
	uint64_t now, hz;

	__asm__ volatile("mrs %0, cntpct_el0" : "=r"(now));
	__asm__ volatile("mrs %0, cntfrq_el0" : "=r"(hz));
	return hz ? now / hz * 1000000 + now % hz * 1000000 / hz : 0;
}

static uint64_t l0[512] __attribute__((aligned(4096)));
static uint64_t l1[512] __attribute__((aligned(4096)));
static uint64_t l2[512] __attribute__((aligned(4096)));

uint64_t eltay_counter(void) {
	uint64_t now;

	__asm__ volatile("mrs %0, cntpct_el0" : "=r"(now));
	return now;
}

static void emit(const char *s) {
	volatile uint32_t *u = (void *)(uintptr_t)UART_BASE;
	while (*s) {
		unsigned limit = 1000000;
		while (--limit) {
			if (PL011 ? !(u[6] & 32) : (u[5] & 32)) {
				break;
			}
		}
		if (!limit) {
			return;
		}
		u[0] = (unsigned char)*s++;
	}
}

static void hex(const char *label, uint64_t v) {
	int shift;
	char digit[2] = {0, 0};
	emit(label);
	emit("0x");
	for (shift = 60; shift >= 0; shift -= 4) {
		digit[0] = "0123456789abcdef"[(v >> shift) & 15];
		emit(digit);
	}
	emit("\r\n");
}

static void stop(const char *why) {
	emit("ELTAY-E1 FAIL ");
	emit(why);
	emit("\r\n");
	for (;;) {
		__asm__ volatile("wfe");
	}
}

void eltay_sc_early(uintptr_t fdt, uint64_t el, uint64_t mpidr, uintptr_t image) {
	uint64_t hz;
	emit("ELTAY-E1 ENTRY\r\n");
	hex("entry_el=", el);
	hex("mpidr=", mpidr);
	hex("image=", image);
	hex("fdt=", fdt);
	if (image != 0x892400000ULL) {
		stop("Image PA");
	}
	if (el != 1 && el != 2) {
		stop("entry EL");
	}
	if (mpidr & 0xff00ffffffULL) {
		stop("CPU0 required");
	}
	if (&_data_vma[0] != &_data_lma[0]) {
		stop("identity data required");
	}
	__asm__ volatile("mrs %0, cntfrq_el0" : "=r"(hz));
	hex("counter_hz=", hz);
	if (hz != COUNTER_HZ) {
		stop("counter frequency");
	}
	if (mcom03_wdt_adopt(&eltay_watchdog, mcom03_sip_watchdog_call,
	        eltay_counter(), hz)) {
		stop("watchdog adoption");
	}
	hex("watchdog_timeout_s=", eltay_watchdog.timeout_s);
	emit("ELTAY-E1 ADOPTED\r\n");
}

void eltay_sc_boot_poll(void) {
	if (!eltay_watchdog.owner
	    && mcom03_wdt_step(&eltay_watchdog, mcom03_sip_watchdog_call,
	           eltay_counter(), 0)
	           < 0) {
		hex("ping_now=", eltay_counter());
		hex("ping_last=", eltay_watchdog.last);
		hex("ping_frequency=", eltay_watchdog.frequency);
		stop("bootstrap PING");
	}
}

void eltay_sc_bootstrap(void) {
	uint64_t base = (uintptr_t)_ram_base, size;
	uint64_t fdt = eltay_sc_boot_context.fdt, sctlr;
	unsigned i;
	uint32_t total;
	const unsigned char *blob = (const void *)(uintptr_t)fdt;
	__asm__ volatile("ldr %0, =_ram_size" : "=r"(size));
	if (base != 0x892400000ULL || (size != 0x4000000 && size != 0x6000000)
	    || eltay_sc_boot_context.image != base
	    || (uintptr_t)_reserve_end > base + size || !fdt || (fdt & 7)
	    || fdt >= (1ULL << 39)) {
		stop("load geometry");
	}
	total = (uint32_t)blob[4] << 24 | (uint32_t)blob[5] << 16
	        | (uint32_t)blob[6] << 8 | blob[7];
	if (total > (1ULL << 39) - fdt
	    || eltay_fdt_check(blob, total, base, size, fdt)) {
		stop("FDT memory/reservations");
	}
	boot_fdt_size = total;
	for (i = 0; i < total; ++i) {
		boot_fdt[i] = blob[i];
		if (!(i & 0xffff)) {
			eltay_sc_boot_poll();
		}
	}
	eltay_sc_boot_poll();
	/* Map RAM as Normal and other identity blocks as Device/XN. */
	for (i = 0; i < 512; ++i) {
		uint64_t pa = (uint64_t)i * GIB;
		l1[i] = pa | 0x401 | (3ULL << 53);
		pa = (base & ~(GIB - 1)) + (uint64_t)i * BLOCK;
		l2[i] = pa | 0x401 | (3ULL << 53);
		if (pa >= base && pa + BLOCK <= base + size) {
			l2[i] = pa | 0x705 | (1ULL << 54);
		}
	}
	l1[base / GIB] = (uintptr_t)l2 | 3;
	l0[0] = (uintptr_t)l1 | 3;
	dcache_flush(l0, sizeof(l0));
	dcache_flush(l1, sizeof(l1));
	dcache_flush(l2, sizeof(l2));
	eltay_sc_boot_poll();
	__asm__ volatile("msr ttbr0_el1, %0\nmsr ttbr1_el1, %0\nisb"
	    :
	    : "r"((uintptr_t)l0)
	    : "memory");
	mmu_on();
	__asm__ volatile("mrs %0, sctlr_el1" : "=r"(sctlr));
	hex("sctlr_el1=", sctlr);
	hex("ram_end=", base + size);
	hex("image_end=", (uintptr_t)_reserve_end);
	emit("ELTAY-E1 MMU EL1\r\n");
	eltay_sc_boot_poll();
}
