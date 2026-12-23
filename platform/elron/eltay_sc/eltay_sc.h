#ifndef DRIVERS_ELTAY_SC_H_
#define DRIVERS_ELTAY_SC_H_

#include <stddef.h>
#include <stdint.h>

#include <drivers/mcom03_sip_watchdog.h>

extern struct mcom03_wdt eltay_watchdog;

uint64_t eltay_counter(void);
const void *eltay_boot_fdt(size_t *size);
void eltay_heartbeat_quiet(int quiet);

#endif
