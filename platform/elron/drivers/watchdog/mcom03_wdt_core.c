#include <drivers/mcom03_sip_watchdog.h>

int mcom03_wdt_adopt(struct mcom03_wdt *wdt, mcom03_wdt_call_t call,
    uint64_t now, uint64_t frequency) {
	uint64_t timeout;

	wdt->failed = 1;
	wdt->owner = 0;
	wdt->pings = 0;
	wdt->max_gap = 0;
	if (!call || frequency < 4 || frequency > 1000000000
	    || call(MCOM03_WDT_STATUS) != 1) {
		return -1;
	}
	timeout = call(MCOM03_WDT_TIMEOUT);
	if (!timeout || timeout > 3600 || now > UINT64_MAX - frequency
	    || call(MCOM03_WDT_PING)) {
		return -1;
	}
	wdt->frequency = frequency;
	wdt->timeout_s = timeout;
	wdt->next = now + frequency / 4;
	wdt->last = now;
	wdt->pings = 1;
	wdt->failed = 0;
	return 0;
}

int mcom03_wdt_step(struct mcom03_wdt *wdt, mcom03_wdt_call_t call,
    uint64_t now, unsigned owner) {
	uint64_t gap;

	if (wdt->failed || owner != wdt->owner) {
		return -1;
	}
	if (now < wdt->last || now > UINT64_MAX - wdt->frequency) {
		wdt->failed = 1;
		return -1;
	}
	if (now < wdt->next) {
		return 0;
	}
	gap = now - wdt->last;
	if (gap > wdt->frequency * 2 + wdt->frequency / 4 || call(MCOM03_WDT_PING)) {
		wdt->failed = 1;
		return -1;
	}
	if (gap > wdt->max_gap) {
		wdt->max_gap = gap;
	}
	++wdt->pings;
	wdt->last = now;
	wdt->next = now + wdt->frequency / 4;
	return 1;
}

int mcom03_wdt_handover(struct mcom03_wdt *wdt) {
	if (wdt->failed || wdt->owner) {
		return -1;
	}
	wdt->owner = 1;
	return 0;
}
