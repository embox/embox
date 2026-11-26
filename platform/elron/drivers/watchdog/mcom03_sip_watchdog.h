#ifndef DRIVERS_MCOM03_SIP_WATCHDOG_H_
#define DRIVERS_MCOM03_SIP_WATCHDOG_H_
#include <stdint.h>

enum mcom03_wdt_command {
	MCOM03_WDT_STATUS = 1,
	MCOM03_WDT_PING = 3,
	MCOM03_WDT_TIMEOUT = 5,
};

typedef uint64_t (*mcom03_wdt_call_t)(unsigned command);
struct mcom03_wdt {
	uint64_t frequency, next, last, max_gap, pings;
	uint32_t timeout_s, owner, failed;
};

uint64_t mcom03_sip_watchdog_call(unsigned command);
int mcom03_wdt_adopt(struct mcom03_wdt *, mcom03_wdt_call_t, uint64_t, uint64_t);
int mcom03_wdt_step(struct mcom03_wdt *, mcom03_wdt_call_t, uint64_t, unsigned);
int mcom03_wdt_handover(struct mcom03_wdt *);
#endif
