/**
 * @file
 *
 * @date 07.04.2026
 * @author Anton Bondarev
 */

#include <errno.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>

#include <hal/reg.h>

#include <config/board_config.h>

/* FROM board_config.h*/

#define MOD_NAME_TMR      "TMR"
#define MOD_NAME_USBD     "USBD"
#define MOD_NAME_USBH     "USBH"

#define SIU_REGS          ((volatile struct siu_regs *) CONF_SIU_REGION_BASE)

struct siu_regs {
	volatile const uint32_t CHIPID_reg; /*!< Chip identifier */

	volatile uint32_t SERVCTL_reg; /*!< Service mode register */

	volatile const uint32_t CPESTAT; /*!< CPE status register */

	volatile uint32_t LOCK; /*!< Lock configuration register */

	volatile uint32_t CORE1_CLKEN; /*!< Core 1 clock enable register */

	volatile uint32_t CORE1_RSTDIS; /*!< Core 1 reset disable register */

	volatile uint32_t CORE1_RVECT; /*!< Core 1 reset vector register */

	volatile uint32_t CORE1_CONF; /*!< Core 1 configuration register */

	volatile uint32_t SSRAMSCR; /*!< System SRAM sleep control register */

	volatile uint32_t SSRAMMCR; /*!< System SRAM margin control register */

	volatile uint32_t PSRAMSMCR; /*!< Periperals SRAM sleep and margin control register */

	volatile uint32_t CCSMCR; /*!< Core caches sleep and margin control register */

	volatile uint32_t INTEN; /*!< Interrupt enable register */

	volatile const uint32_t RIS; /*!< Raw interrupt status register */

	volatile const uint32_t MIS; /*!< Masked interrupt status register */

	volatile uint32_t ICLR; /*!< Interrupt clear register */

	volatile uint32_t RCCTRL; /*!< RC generator control register */

	volatile uint32_t LDOCTRL; /*!< LDO control register */

	volatile uint32_t BGPCTRL; /*!< Bandgap control register */

	volatile uint32_t TSENSCTRL; /*!< Tempreture sensor control register */

	volatile uint32_t TMRCFG; /*!< Timers external clock config */

	volatile uint32_t TMREN; /*!< Timers counting enable register */

	volatile uint32_t PWMEN; /*!< PWM counting enable register */

	volatile uint32_t PWMSYNC; /*!< Sync PWM register */

	volatile uint32_t EMMUXCTRL; /*!< Extrernal memory multiplexor control register */

	volatile uint32_t TIMEOUT; /*!< Timeout register */

	volatile uint32_t FRSTEN; /*!< Fault reset enable register */

	volatile uint32_t FSTAT; /*!< Fault status regsiter */

	volatile uint32_t TMRMUX[16];
	volatile uint32_t Reserved0[20];

	volatile uint32_t NODESTEST; /*!< Nodes selftest start and status register */

	volatile uint32_t Reserved1[3];

	volatile const uint32_t NODE0ECNT; /*!< Node 0 error counter register */

	volatile uint32_t NODE0CTRL; /*!< Node 0 control register */

	volatile const uint32_t NODE1ECNT; /*!< Node 1 error counter register */

	volatile uint32_t NODE1CTRL; /*!< Node 1 control register */

	volatile const uint32_t NODE2ECNT; /*!< Node 2 error counter register */

	volatile uint32_t NODE2CTRL; /*!< Node 2 control register */

	volatile const uint32_t NODE3ECNT; /*!< Node 3 error counter register */

	volatile uint32_t NODE3CTRL; /*!< Node 3 control register */

	volatile const uint32_t NODE4ECNT; /*!< Node 4 error counter register */

	volatile uint32_t NODE4CTRL; /*!< Node 4 control register */
};


int sys_ctrl_enable_tmr(int num) {
	REG32_ORIN(&SIU_REGS->TMREN, (1 << num));
	return 0;
}

int sys_ctrl_disable_tmr(int num) {
	REG32_CLEAR(&SIU_REGS->TMREN, (1 << num));
	return 0;
}

int sys_ctrl_enable_dev(const char *name) {
    int num;

    if (0 == strncmp(name, MOD_NAME_TMR, sizeof(MOD_NAME_TMR) - 1)) {
       //num = name[sizeof(MOD_NAME_TMR) - 1]  - '0';
		num = atoi(&name[sizeof(MOD_NAME_TMR) - 1]);

        sys_ctrl_enable_tmr(num);
        return 0;
    }

    return -ENOSUPP;
}

int sys_ctrl_set_pwr_usbd(int num, int mode) {
#if 0
	uint32_t reg;

	reg = SIU_REGS->PSRAMSMCR;
	reg &= ~(USB0DC_RM)
#endif
	return 0;
}

int sys_ctrl_set_pwr_mode(const char *name, int mode) {
	int num;

    if (0 == strncmp(name, MOD_NAME_USBD, sizeof(MOD_NAME_USBD) - 1)) {
        num = name[sizeof(MOD_NAME_USBD) - 1]  - '0';
        sys_ctrl_set_pwr_usbd(num, mode);
        return 0;
    }
    return -ENOSUPP;
}