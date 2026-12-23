#include <inttypes.h>
#include <stddef.h>

#include <drivers/eltay_sc.h>
#include <embox/unit.h>
#include <kernel/printk.h>
#include <kernel/sched/schedee_priority.h>
#include <kernel/thread.h>
#include <kernel/time/ktime.h>
#include <util/err.h>

#include "boot.h"

EMBOX_UNIT_INIT(eltay_liveness_init);

static unsigned heartbeat_quiet;
/* Quiet scopes nest across command and scene tasks. */
void eltay_heartbeat_quiet(int quiet) {
	if (quiet) {
		__atomic_fetch_add(&heartbeat_quiet, 1, __ATOMIC_RELAXED);
	}
	else {
		__atomic_fetch_sub(&heartbeat_quiet, 1, __ATOMIC_RELAXED);
	}
}

static void *feed(void *unused) {
	uint64_t start = eltay_counter(), next = start;
	(void)unused;
	if (mcom03_wdt_step(&eltay_watchdog, mcom03_sip_watchdog_call, start, 1) < 0) {
		printk("ELTAY-E1 FAIL handover PING\n");
		return NULL;
	}
	printk("ELTAY-E1 READY owner=thread\n");
	for (;;) {
		uint64_t now = eltay_counter();
		if (mcom03_wdt_step(&eltay_watchdog, mcom03_sip_watchdog_call, now, 1) < 0) {
			printk("ELTAY-E1 FAIL runtime PING\n");
			return NULL;
		}
		if (now >= next && !__atomic_load_n(&heartbeat_quiet, __ATOMIC_RELAXED)) {
			printk("ELTAY-E1 ALIVE seconds=%" PRIu64 " pings=%" PRIu64
			       " max_gap_us=%" PRIu64 "\n",
			    (now - start) / eltay_watchdog.frequency, eltay_watchdog.pings,
			    eltay_watchdog.max_gap * 1000000 / eltay_watchdog.frequency);
			next = now + eltay_watchdog.frequency * 5;
		}
		ksleep(10);
	}
}

static int eltay_liveness_init(void) {
	struct thread *thread;
	eltay_sc_boot_poll();
	thread = thread_create(THREAD_FLAG_SUSPENDED | THREAD_FLAG_DETACHED, feed,
	    NULL);
	if (ptr2err(thread)) {
		return ptr2err(thread);
	}
	if (schedee_priority_set(&thread->schedee, 150)
	    || mcom03_wdt_handover(&eltay_watchdog)) {
		thread_delete(thread);
		return -1;
	}
	return thread_launch(thread);
}
