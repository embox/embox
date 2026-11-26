#include <drivers/mcom03_sip_watchdog.h>

#define MCOM03_SIP_WATCHDOG 0xc2000001u

uint64_t mcom03_sip_watchdog_call(unsigned command) {
	register uint64_t x0 __asm__("x0") = MCOM03_SIP_WATCHDOG;
	register uint64_t x1 __asm__("x1") = command;
	register uint64_t x2 __asm__("x2") = 0;
	register uint64_t x3 __asm__("x3") = 0;
	register uint64_t x4 __asm__("x4") = 0;
	register uint64_t x5 __asm__("x5") = 0;
	register uint64_t x6 __asm__("x6") = 0;
	register uint64_t x7 __asm__("x7") = 0;
	if (command != MCOM03_WDT_STATUS && command != MCOM03_WDT_PING
	    && command != MCOM03_WDT_TIMEOUT) {
		return UINT64_MAX;
	}
	__asm__ volatile("smc #0"
	    : "+r"(x0), "+r"(x1), "+r"(x2), "+r"(x3), "+r"(x4), "+r"(x5), "+r"(x6),
	    "+r"(x7)
	    :
	    : "x8", "x9", "x10", "x11", "x12", "x13", "x14", "x15", "x16", "x17",
	    "cc", "memory");
	return x0;
}
