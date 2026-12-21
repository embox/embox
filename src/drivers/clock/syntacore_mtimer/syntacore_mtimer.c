/**
 * @file
 *
 * @brief Syntacore mtimer
 *
 * @date 12.12.2019
 * @author Anastasia Nizharadze
 */

#include <stddef.h>
#include <stdint.h>

#include <asm/csr.h>
#include <framework/mod/options.h>
#include <hal/clock.h>
#include <hal/reg.h>
#include <kernel/irq.h>
#include <kernel/time/clock_source.h>
#include <kernel/time/time.h>

#define BASE_ADDR OPTION_GET(NUMBER, base_addr)
#define RTC_FREQ  OPTION_GET(NUMBER, rtc_freq)

#define NSEC_PER_CYCLE (NSEC_PER_SEC / RTC_FREQ)
#define CYCLE_PER_NSEC (RTC_FREQ / NSEC_PER_SEC)
#define CYCLE_PER_TICK (RTC_FREQ / JIFFIES_PERIOD)

#define TIMER_CTRL      (BASE_ADDR + 0x00)
#define TIMER_DIV       (BASE_ADDR + 0x04)
#define CLINT_MTIME     (BASE_ADDR + 0x08)
#define CLINT_MTIMEH    (BASE_ADDR + 0x0c)
#define CLINT_MTIMECMP  (BASE_ADDR + 0x10)
#define CLINT_MTIMECMPH (BASE_ADDR + 0x14)

/* TIMER_CTRL */
#define TIMER_CTRL_EN     (1 << 0)
#define TIMER_CTRL_CLKSRC (1 << 1)

static uint64_t prev_mtimecmp;
static uint64_t curr_mtimecmp;

static uint64_t sc_clint_get_mtime(void) {
#if __riscv_xlen == 64
	return REG64_LOAD(CLINT_MTIME);
#else  /* __riscv_xlen == 32 */
	uint32_t hi, lo;

	do {
		hi = REG32_LOAD(CLINT_MTIMEH);
		lo = REG32_LOAD(CLINT_MTIME);
	} while (hi != REG32_LOAD(CLINT_MTIMEH));
#endif /* __riscv_xlen */

	return ((uint64_t)hi << 32) | lo;
}

void sc_clint_set_mtimecmp(uint64_t val) {
#if __riscv_xlen == 64
	REG64_STORE(CLINT_MTIMECMP, val);
#else  /* __riscv_xlen == 32 */
	/* Set high word to max first to avoid triggering interrupt */
	REG32_STORE(CLINT_MTIMECMPH, 0xffffffff);
	REG32_STORE(CLINT_MTIMECMP, (uint32_t)(val & 0xffffffff));
	REG32_STORE(CLINT_MTIMECMPH, (uint32_t)(val >> 32));
#endif /* __riscv_xlen */
}

static cycle_t sc_mtimer_get_cycles(struct clock_source *cs) {
	return (cycle_t)(sc_clint_get_mtime() - prev_mtimecmp);
}

static uint64_t sc_mtimer_get_time(struct clock_source *cs) {
#if NSEC_PER_CYCLE >= 1
	return sc_clint_get_mtime() * NSEC_PER_CYCLE;
#else
	return sc_clint_get_mtime() / CYCLE_PER_NSEC;
#endif
}

static irq_return_t sc_mtimer_irq_handler(unsigned int irq_nr, void *data) {
	unsigned int ticks;

	ticks = (sc_clint_get_mtime() - curr_mtimecmp) / CYCLE_PER_TICK + 1;

	prev_mtimecmp = curr_mtimecmp;
	curr_mtimecmp += ticks * CYCLE_PER_TICK;

	sc_clint_set_mtimecmp(curr_mtimecmp);

	clock_handle_ticks(data, ticks);

	return IRQ_HANDLED;
}

static int sc_mtimer_set_periodic(struct clock_source *cs) {
	unsigned int irq;

	REG32_STORE(TIMER_DIV, 0);
	REG32_STORE(TIMER_CTRL, TIMER_CTRL_EN);

	sc_clint_set_mtimecmp(0);

	irq = irqctrl_set_level(RISCV_IRQ_TIMER, 1);
	irq_attach(irq, sc_mtimer_irq_handler, 0, cs, NULL);

	return 0;
}

static struct time_counter_device sc_mtimer_counter_device = {
    .get_cycles = sc_mtimer_get_cycles,
    .get_time = sc_mtimer_get_time,
    .cycle_hz = RTC_FREQ,
};

static struct time_event_device sc_mtimer_event_device = {
    .set_periodic = sc_mtimer_set_periodic,
};

CLOCK_SOURCE_DEF(syntacore_mtimer, NULL, NULL, &sc_mtimer_event_device,
    &sc_mtimer_counter_device);
