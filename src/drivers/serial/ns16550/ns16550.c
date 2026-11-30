/**
 * @file
 * @brief
 *
 * @author  Anton Kozlov
 * @date    12.10.2012
 */
#include <assert.h>
#include <errno.h>
#include <kernel/irq.h>
#include <stdint.h>

#include <drivers/common/memory.h>
#include <drivers/serial/uart_dev.h>
#include <framework/mod/options.h>
#include <hal/reg.h>

#define DW_APB OPTION_GET(BOOLEAN, dw_apb)

__attribute__((weak)) uint64_t ns16550_clock_us(void) { return 0; }

#define CLK_FREQ     OPTION_GET(NUMBER, clk_freq)
#define REG_WIDTH    OPTION_GET(NUMBER, reg_width)
#define MEM32_ACCESS OPTION_GET(BOOLEAN, mem32_access)
#define USE_BOARD_CONF OPTION_GET(BOOLEAN, use_bconf)

#ifdef RALINK
/**
 * Redefinition for Ralink layout
 * (R) - read only
 * (W) - write only
 * (R/W) - read/write
 * (RC) - read/clear
 */
#define UART_RHR(base) (base + REG_WIDTH * 0) /* (R) Receiver Holding Reg */
#define UART_THR(base) (base + REG_WIDTH * 1) /* (W) Transmitter Holding Reg */
#define UART_IER(base) (base + REG_WIDTH * 2) /* (R/W) Interrupt Enable Reg */
#define UART_ISR(base) (base + REG_WIDTH * 3) /* (R) Interrupt Status Reg */
#define UART_FCR(base) (base + REG_WIDTH * 4) /* (R/W) FIFO Control Reg */
#define UART_LCR(base) (base + REG_WIDTH * 5) /* (R/W) Line Control Reg */
#define UART_MCR(base) (base + REG_WIDTH * 6) /* (R/W) Modem Control Reg */
#define UART_LSR(base) (base + REG_WIDTH * 7) /* (RC) Line Status Reg */
#define UART_MSR(base) (base + REG_WIDTH * 8) /* (RC) Modem Status Reg - not for uartlite*/
#define UART_SPR(base) (base + REG_WIDTH * 9) /* (R/W) Scratch Pad Reg */

/**
 * Ralink ignore DLAB = 1 settting (for ns16550 compatibility)
 * but use its' own registers
 */
/* (R/W) Baudrate Divisor’s as 16-bit value */
#define UART_DL(base) (base + REG_WIDTH * 10)
/* (R/W) Baudrate Divisor’s Constant Least Significant Byte */
#define UART_DLL(base) (base + REG_WIDTH * 11)
/* (R/W) Baudrate Divisor’s Constant Most Significant Byte */
#define UART_DLM(base) (base + REG_WIDTH * 12)
//#define UART_PSD(base) (base + REG_WIDTH * 5) /* (W) Prescaler Division */
/* End of RALINK specific regs */
#else
/**
 * General Register Set
 * 
 * (R) - read only
 * (W) - write only
 * (R/W) - read/write
 */
#define UART_RHR(base) (base + REG_WIDTH * 0) /* (R) Receiver Holding Reg */
#define UART_THR(base) (base + REG_WIDTH * 0) /* (W) Transmitter Holding Reg */
#define UART_IER(base) (base + REG_WIDTH * 1) /* (R/W) Interrupt Enable Reg */
#define UART_ISR(base) (base + REG_WIDTH * 2) /* (R) Interrupt Status Reg */
#define UART_FCR(base) (base + REG_WIDTH * 2) /* (W) FIFO Control Reg */
#define UART_LCR(base) (base + REG_WIDTH * 3) /* (R/W) Line Control Reg */
#define UART_MCR(base) (base + REG_WIDTH * 4) /* (R/W) Modem Control Reg */
#define UART_LSR(base) (base + REG_WIDTH * 5) /* (R) Line Status Reg */
#define UART_MSR(base) (base + REG_WIDTH * 6) /* (R) Modem Status Reg */
#define UART_SPR(base) (base + REG_WIDTH * 7) /* (R/W) Scratch Pad Reg */

/**
 * Registers accesible only when DLAB = 1
 * 
 * (R) - read only
 * (W) - write only
 * (R/W) - read/write
 */
/* (R/W) Baudrate Divisor’s Constant Least Significant Byte */
#define UART_DLL(base) (base + REG_WIDTH * 0)
/* (R/W) Baudrate Divisor’s Constant Most Significant Byte */
#define UART_DLM(base) (base + REG_WIDTH * 1)
#define UART_PSD(base) (base + REG_WIDTH * 5) /* (W) Prescaler Division */
#endif	/*End of #ifdef RALINK */

#define UART_IER_DR   (1U << 0) /* Data Ready */
#define UART_IER_THRE (1U << 1) /* Transmit-hold-register empty */
#define UART_IER_RLS  (1U << 2) /* Receiver Line Status */
#define UART_IER_MS   (1U << 3) /* Modem Status */
#define UART_IER_TE   (1U << 6) /* DMA Rx End */
#define UART_IER_RE   (1U << 7) /* DMA Tx End */

#define UART_FCR_ENABLE   (1U << 0)
#define UART_FCR_RX_RESET (1U << 1)

#define UART_LCR_PE   (1U << 3) /* Parity Enable */
#define UART_LCR_EP   (1U << 4) /* Even Parity */
#define UART_LCR_FP   (1U << 5) /* Force Parity */
#define UART_LCR_SB   (1U << 6) /* Set Break */
#define UART_LCR_DLAB (1U << 7) /* Divisor Latch Access Bit */

#define UART_LSR_DR   (1U << 0) /* Data Ready */
#define UART_LSR_OE   (1U << 1) /* Overrun Error */
#define UART_LSR_PE   (1U << 2) /* Parity Error */
#define UART_LSR_FE   (1U << 3) /* Framing Error */
#define UART_LSR_BI   (1U << 4) /* Break Interrupt */
#define UART_LSR_THRE (1U << 5) /* Transmit-hold-register empty */
#define UART_LSR_TE   (1U << 6) /* Transmitter empty */
#define UART_LSR_FDE  (1U << 7) /* FIFO data Error */

#if MEM32_ACCESS
static_assert(REG_WIDTH == 4, "");

#define UART_REG_LOAD(addr)        REG32_LOAD(addr)
#define UART_REG_STORE(addr, val)  REG32_STORE(addr, val)
#define UART_REG_ORIN(addr, mask)  REG32_ORIN(addr, mask)
#define UART_REG_CLEAR(addr, mask) REG32_CLEAR(addr, mask)
#define UART_REG_ANDIN(addr, mask) REG32_ANDIN(addr, mask)
#else
static_assert(REG_WIDTH > 0, "");

#define UART_REG_LOAD(addr)        REG8_LOAD(addr)
#define UART_REG_STORE(addr, val)  REG8_STORE(addr, val)
#define UART_REG_ORIN(addr, mask)  REG8_ORIN(addr, mask)
#define UART_REG_CLEAR(addr, mask) REG8_CLEAR(addr, mask)
#define UART_REG_ANDIN(addr, mask) REG8_ANDIN(addr, mask)
#endif

#if USE_BOARD_CONF
#include "uart_setup_hw_board_config.inc"
#else
static inline int uart_setup_hw(struct uart *dev) {
	return 0;
}
#endif /* USE_BOARD_CONF */

static int wait_tx(struct uart *dev, uint32_t mask) {
	uint64_t start = ns16550_clock_us();
	unsigned left = OPTION_GET(NUMBER, poll_limit);
	unsigned bounded = left;
	uint64_t timeout = OPTION_GET(NUMBER, tx_timeout_us);
	while (!(UART_REG_LOAD(UART_LSR(dev->base_addr)) & mask)) {
		if ((bounded && !--left) || (timeout && ns16550_clock_us() - start >= timeout)) {
			/* Recheck readiness after a deadline check that can span preemption. */
			return (UART_REG_LOAD(UART_LSR(dev->base_addr)) & mask) ? 0 : -ETIMEDOUT;
		}
	}
	return 0;
}

irq_return_t ns16550_irq_handler(unsigned int irq, void *data) {
	struct uart *dev = data;
	extern irq_return_t uart_irq_handler(unsigned int, void *);
	if (DW_APB) {
		uint32_t iir = UART_REG_LOAD(UART_ISR(dev->base_addr));
		if ((iir & 15) == 7) {
			(void)UART_REG_LOAD(dev->base_addr + 0x7c);
			return IRQ_HANDLED;
		}
		(void)UART_REG_LOAD(UART_LSR(dev->base_addr));
	}
	return uart_irq_handler(irq, data);
}

static int ns16550_setup(struct uart *dev, const struct uart_params *params) {
	int err = wait_tx(dev, UART_LSR_TE);
	if (err) { return err; }
	if (DW_APB) {
		UART_REG_CLEAR(UART_IER(dev->base_addr), UART_IER_DR | UART_IER_RLS);
		/* Clear the pending RX timeout before enabling receive interrupts. */
		UART_REG_STORE(UART_FCR(dev->base_addr), UART_FCR_ENABLE | UART_FCR_RX_RESET);
		(void)UART_REG_LOAD(dev->base_addr + 0x7c);
	}

	if (params->uart_param_flags & UART_PARAM_FLAGS_USE_IRQ) {
		UART_REG_ORIN(UART_IER(dev->base_addr), UART_IER_DR | (DW_APB ? UART_IER_RLS : 0));
	}

#if CLK_FREQ
	uint16_t baud_divisor;
	uint8_t lcr;

	baud_divisor = (CLK_FREQ + (params->baud_rate * 8))
	               / (params->baud_rate * 16);

	lcr = UART_REG_LOAD(UART_LCR(dev->base_addr));
	UART_REG_STORE(UART_LCR(dev->base_addr), lcr | UART_LCR_DLAB);
	UART_REG_STORE(UART_DLL(dev->base_addr), baud_divisor & 0xff);
	UART_REG_STORE(UART_DLM(dev->base_addr), (baud_divisor >> 8) & 0xff);
	UART_REG_STORE(UART_LCR(dev->base_addr), lcr);
#endif

	uart_setup_hw(dev);

	return 0;
}

static int ns16550_irq_en(struct uart *dev, const struct uart_params *params) {
	UART_REG_ORIN(UART_IER(dev->base_addr), UART_IER_DR | (DW_APB ? UART_IER_RLS : 0));

	return 0;
}

static int ns16550_irq_dis(struct uart *dev, const struct uart_params *params) {
	UART_REG_CLEAR(UART_IER(dev->base_addr), UART_IER_DR | (DW_APB ? UART_IER_RLS : 0));

	return 0;
}

static int ns16550_putc(struct uart *dev, int ch) {
	int err = wait_tx(dev, UART_LSR_THRE);
	if (err) { return err; }

	UART_REG_STORE(UART_THR(dev->base_addr), ch);

	return 0;
}

static int ns16550_getc(struct uart *dev) {
	return UART_REG_LOAD(UART_RHR(dev->base_addr));
}

static int ns16550_has_symbol(struct uart *dev) {
	return UART_REG_LOAD(UART_LSR(dev->base_addr)) & UART_LSR_DR;
}

const struct uart_ops ns16550_uart_ops = {
    .uart_getc = ns16550_getc,
    .uart_putc = ns16550_putc,
    .uart_hasrx = ns16550_has_symbol,
    .uart_setup = ns16550_setup,
    .uart_irq_en = ns16550_irq_en,
    .uart_irq_dis = ns16550_irq_dis,
};
