#include <assert.h>
#include <errno.h>
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <termios.h>
#include <unistd.h>

#include <drivers/eltay_sc.h>
#include <drivers/serial/uart_dev.h>
#include <framework/mod/options.h>
#include <hal/cache.h>
#include <hal/clock.h>
#include <hal/mmu.h>
#include <hal/reg.h>
#include <kernel/sched/schedee_priority.h>
#include <kernel/thread.h>
#include <kernel/time/ktime.h>
#include <mem/page.h>
#include <mem/phymem.h>
#include <mem/vmem.h>
#include <util/err.h>

#define REQUIRE(x)                                       \
	do {                                                 \
		if (!(x)) {                                      \
			printf("ELTAY-E2 FAIL line=%d\n", __LINE__); \
			return -1;                                   \
		}                                                \
	} while (0)

static uint32_t crc32(const void *data, size_t size) {
	const unsigned char *p = data;
	uint32_t crc = ~0u;
	unsigned bit;

	while (size--) {
		crc ^= *p++;
		for (bit = 0; bit < 8; ++bit) {
			crc = crc >> 1 ^ (0xedb88320u & -(crc & 1));
		}
	}
	return ~crc;
}

static uintptr_t descriptor(uintptr_t address) {
	uintptr_t *table = mmu_get_root(vmem_current_context());
	int level;

	for (level = 0; level < MMU_LAST_LEVEL; ++level) {
		uintptr_t *entry = table
		                   + ((address & MMU_MASK(level)) >> MMU_SHIFT(level));
		if (!(*entry & 1)) {
			return 0;
		}
		table = mmu_get(level, entry);
	}
	return table[(address & MMU_MASK(MMU_LAST_LEVEL)) >> MMU_SHIFT(MMU_LAST_LEVEL)];
}

static int memory_test(void) {
	volatile uint64_t *a = phymem_alloc(1), *b = phymem_alloc(1),
	                  *alias = phymem_alloc(1);
	mmu_ctx_t ctx = vmem_current_context();
	size_t fdt_size;
	const unsigned char *fdt = eltay_boot_fdt(&fdt_size);
	uint64_t normal, device;
	REQUIRE(a && b && alias);
	REQUIRE((ARCH_REG_LOAD(SCTLR_EL1) & 0x1005) == 0x1005);
	REQUIRE((ARCH_REG_LOAD(MAIR_EL1) & 0xffff) == 0xff00);
	REQUIRE((ARCH_REG_LOAD(TCR_EL1) & UINT64_C(0x70000ffff))
	        == UINT64_C(0x200003510));
	REQUIRE((uintptr_t)mmu_get_root(ctx) >= 0x892400000ULL
	        && (uintptr_t)mmu_get_root(ctx) < 0x896400000ULL);
	REQUIRE((uintptr_t)a > UINT32_MAX && (uintptr_t)b > UINT32_MAX
	        && (uintptr_t)alias > UINT32_MAX);
	REQUIRE(vmem_translate(ctx, (uintptr_t)a, NULL) == (uintptr_t)a);
	*a = UINT64_C(0x12345678abcdef01);
	*b = UINT64_C(0x9182736455463728);
	REQUIRE(!vmem_map_region(ctx, (uintptr_t)a, (uintptr_t)alias, MMU_PAGE_SIZE,
	    PROT_READ | PROT_WRITE));
	REQUIRE(*alias == *a);
	REQUIRE(!vmem_map_region(ctx, (uintptr_t)b, (uintptr_t)alias, MMU_PAGE_SIZE,
	    PROT_READ | PROT_WRITE));
	REQUIRE(*alias == *b);
	REQUIRE(!vmem_map_region(ctx, (uintptr_t)alias, (uintptr_t)alias,
	    MMU_PAGE_SIZE, PROT_READ | PROT_WRITE));
	normal = descriptor((uintptr_t)a);
	device = descriptor(0x01750000);
	/* The PL011 control profile maps a different UART window. */
	if (!device) {
		device = descriptor(0x09000000);
	}
	REQUIRE((normal & 0x70c) == 0x704 && (normal & (1ULL << 53)));
	REQUIRE((device & 0x40c) == 0x400 && (device & (1ULL << 53)));
	REQUIRE(fdt_size >= 40 && fdt_size <= 0x200000
	        && (uintptr_t)fdt >= 0x892400000ULL);
	REQUIRE(fdt[0] == 0xd0 && fdt[1] == 0x0d && fdt[2] == 0xfe && fdt[3] == 0xed);
	printf("ELTAY-E2 MMU ttbr=0x%016" PRIx64 " tcr=0x%016" PRIx64
	       " mair=0x%016" PRIx64 " sctlr=0x%016" PRIx64 "\n",
	    (uint64_t)ARCH_REG_LOAD(TTBR0_EL1), (uint64_t)ARCH_REG_LOAD(TCR_EL1),
	    (uint64_t)ARCH_REG_LOAD(MAIR_EL1), (uint64_t)ARCH_REG_LOAD(SCTLR_EL1));
	printf("ELTAY-E2 MEMORY pa=0x%016" PRIxPTR
	       " fdt_bytes=%zu fdt_crc=%08" PRIx32 "\n",
	    (uintptr_t)a, fdt_size, crc32(fdt, fdt_size));
	phymem_free((void *)a, 1);
	phymem_free((void *)b, 1);
	phymem_free((void *)alias, 1);
	return 0;
}

struct worker {
	volatile unsigned long count;
	volatile int stop, failed;
	uint32_t random;
};
static void *stress(void *arg) {
	struct worker *w = arg;

	while (!w->stop) {
		size_t size, i;
		unsigned char *p;
		w->random = w->random * 1664525u + 1013904223u;
		size = 16 + w->random % 65520;
		p = malloc(size);
		if (!p) {
			w->failed = 1;
			break;
		}
		memset(p, w->random & 255, size);
		for (i = 0; i < size; ++i) {
			if (p[i] != (w->random & 255)) {
				w->failed = 1;
			}
		}
		free(p);
		++w->count;
	}
	return NULL;
}

struct workers {
	struct worker data[2];
	struct thread *threads[2];
	unsigned count;
};

static int workers_stop(struct workers *group) {
	unsigned i;
	int result = 0;

	for (i = 0; i < group->count; ++i) {
		group->data[i].stop = 1;
	}
	for (i = 0; i < group->count; ++i) {
		if (thread_join(group->threads[i], NULL)) {
			result = -1;
		}
		if (!group->data[i].count || group->data[i].failed) {
			result = -1;
		}
	}
	return result;
}

static int workers_start(struct workers *group) {
	unsigned i;
	memset(group, 0, sizeof(*group));
	for (i = 0; i < 2; ++i) {
		struct thread *t;
		group->data[i].random = i + 1;
		t = thread_create(THREAD_FLAG_SUSPENDED, stress, &group->data[i]);
		if (ptr2err(t)) {
			goto fail;
		}
		int priority = OPTION_GET(NUMBER, worker_priority);
		if (!priority) {
			priority = schedee_priority_get(&thread_self()->schedee) - 1;
		}
		if (schedee_priority_set(&t->schedee, priority) || thread_launch(t)) {
			thread_terminate(t);
			thread_join(t, NULL);
			goto fail;
		}
		group->threads[group->count++] = t;
	}
	return 0;
fail:
	workers_stop(group);
	return -1;
}

static int stress_test(unsigned msec) {
	struct workers group;
	uint64_t start = eltay_counter(), pings = eltay_watchdog.pings;
	clock_t ticks = clock_sys_ticks();
	REQUIRE(!workers_start(&group));
	ksleep(msec);
	REQUIRE(!workers_stop(&group));
	REQUIRE(clock_sys_ticks() > ticks && eltay_counter() > start);
	REQUIRE(eltay_watchdog.pings > pings && !eltay_watchdog.failed);
	printf("ELTAY-E2 STRESS workers=%lu,%lu ticks=%lu counter=%" PRIu64
	       " pings=%" PRIu64 " max_gap_us=%" PRIu64 "\n",
	    group.data[0].count, group.data[1].count,
	    (unsigned long)(clock_sys_ticks() - ticks), eltay_counter() - start,
	    eltay_watchdog.pings - pings,
	    eltay_watchdog.max_gap * 1000000 / eltay_watchdog.frequency);
	return 0;
}

static int exact(int fd, void *buf, size_t n, int writing) {
	unsigned char *p = buf;

	while (n) {
		ssize_t done = writing ? write(fd, p, n) : read(fd, p, n);
		if (done <= 0) {
			return -1;
		}
		p += done;
		n -= done;
	}
	return 0;
}

static int uart_test(unsigned frames) {
	struct termios saved, raw;
	struct workers group;
	unsigned char buffer[1024], header[12];
	unsigned seq;
	int result = -1;
	uint64_t start_pings = eltay_watchdog.pings;
	REQUIRE(frames && frames <= 65536);
	REQUIRE(!tcgetattr(STDIN_FILENO, &saved));
	raw = saved;
	raw.c_lflag = 0;
	raw.c_iflag = 0;
	raw.c_oflag = 0;
	raw.c_cc[VMIN] = 1;
	raw.c_cc[VTIME] = 0;
	REQUIRE(!workers_start(&group));
	eltay_heartbeat_quiet(1);
	if (tcsetattr(STDIN_FILENO, TCSANOW, &raw)) {
		goto done;
	}
	printf("ELTAY-E2 UART frames=%u max_payload=1024\n", frames);
	fflush(stdout);
	for (seq = 0; seq < frames; ++seq) {
		uint32_t got_seq, length, crc;
		if (exact(STDIN_FILENO, header, sizeof(header), 0)) {
			goto done;
		}
		memcpy(&got_seq, header, 4);
		memcpy(&length, header + 4, 4);
		memcpy(&crc, header + 8, 4);
		if (got_seq != seq || !length || length > sizeof(buffer)
		    || exact(STDIN_FILENO, buffer, length, 0)) {
			goto done;
		}
		if (crc32(buffer, length) != crc
		    || exact(STDOUT_FILENO, header, sizeof(header), 1)
		    || exact(STDOUT_FILENO, buffer, length, 1)) {
			goto done;
		}
	}
	result = 0;
done:
	if (workers_stop(&group)) {
		result = -1;
	}
	tcsetattr(STDIN_FILENO, TCSANOW, &saved);
	printf("ELTAY-E2 UART %s frames=%u workers=%lu,%lu pings=%" PRIu64
	       " max_gap_us=%" PRIu64 "\n",
	    result ? "FAIL" : "PASS", frames, group.data[0].count,
	    group.data[1].count, eltay_watchdog.pings - start_pings,
	    eltay_watchdog.max_gap * 1000000 / eltay_watchdog.frequency);
	fflush(stdout);
	eltay_heartbeat_quiet(0);
	return result;
}

static int tx_timeout_test(void) {
	struct uart *uart = uart_dev_lookup("ttyS0");
	uint64_t start, elapsed;
	int result;
	REQUIRE(uart);
	eltay_heartbeat_quiet(1);
	printf("ELTAY-E2 TX ARMED\n");
	fflush(stdout);
	ksleep(300);
	start = eltay_counter();
	result = uart_putc(uart, '!');
	elapsed = (eltay_counter() - start) * 1000000 / eltay_watchdog.frequency;
	ksleep(700);
	printf("ELTAY-E2 TX result=%d elapsed_us=%" PRIu64 "\n", result, elapsed);
	if (result == -ETIMEDOUT && elapsed > 0 && elapsed < 250000) {
		printf("ELTAY-E2 TX PASS\n");
	}
	else {
		printf("ELTAY-E2 TX FAIL\n");
		fflush(stdout);
		eltay_heartbeat_quiet(0);
		return -1;
	}
	fflush(stdout);
	eltay_heartbeat_quiet(0);
	return 0;
}

static int fault(const char *kind) {
	uintptr_t address = 0x8a0000000ULL;
	if (strcmp(kind, "translation")) {
		void *page = phymem_alloc(1);
		REQUIRE(page);
		address = (uintptr_t)page;
		*(uint32_t *)page = 0xd65f03c0;
		REQUIRE(!vmem_map_region(vmem_current_context(), address, address,
		    MMU_PAGE_SIZE, PROT_READ));
		dcache_flush(page, MMU_PAGE_SIZE);
	}
	printf("ELTAY-E2 FAULT kind=%s address=0x%016" PRIxPTR "\n", kind, address);
	fflush(stdout);
	if (!strcmp(kind, "execute")) {
		((void (*)(void))address)();
	}
	else {
		*(volatile uint64_t *)address = 1;
	}
	printf("ELTAY-E2 FAIL fault returned\n");
	return -1;
}

int main(int argc, char **argv) {
	if (argc >= 2 && !strcmp(argv[1], "uart")) {
		return uart_test(argc == 3 ? strtoul(argv[2], NULL, 0) : 1024);
	}
	if (argc == 2 && !strcmp(argv[1], "tx-timeout")) {
		return tx_timeout_test();
	}
	if (argc == 3 && !strcmp(argv[1], "fault")) {
		return fault(argv[2]);
	}
	if (argc == 2 && !strcmp(argv[1], "recover-uart")) {
		struct uart *uart = uart_dev_lookup("ttyS0");
		struct uart_params params;
		REQUIRE(uart && !uart_get_params(uart, &params));
		REQUIRE(!uart_set_params(uart, &params));
		return 0;
	}
	if (argc == 2 && !strcmp(argv[1], "stats")) {
		eltay_heartbeat_quiet(1);
		printf("ELTAY-E2 STATS pings=%" PRIu64 " max_gap_us=%" PRIu64
		       " failed=%u\n",
		    eltay_watchdog.pings,
		    eltay_watchdog.max_gap * 1000000 / eltay_watchdog.frequency,
		    eltay_watchdog.failed);
		fflush(stdout);
		eltay_heartbeat_quiet(0);
		return 0;
	}
	if (memory_test() || stress_test(2000)) {
		return -1;
	}
	eltay_heartbeat_quiet(1);
	printf("ELTAY-E2 PASS cpu=0\n");
	fflush(stdout);
	eltay_heartbeat_quiet(0);
	return 0;
}
