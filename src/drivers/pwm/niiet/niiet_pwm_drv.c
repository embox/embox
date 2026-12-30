/**
 * @file
 * @brief
 * @author Anton Bondarev
 * @version
 * @date 13.08.2022
 */

#include <util/log.h>

#include <stdint.h>
#include <stddef.h>
#include <errno.h>
#include <assert.h>
#include <stdio.h>

#include <hal/system.h>

#include <kernel/time/time.h>

#include <drivers/pwm.h>
#include <drivers/pin_description.h>
#include <drivers/gpio.h>
#include <drivers/dma.h>
#include <drivers/clk.h>

#include "niiet_pwm_priv.h"
#include "niiet_pwm_regs.h"


#if VG1T_VERSION == 0 /*vg015*/
static inline uint32_t niiet_pwm_get_clk_div(struct niiet_pwm_priv *priv) {
    switch(priv->clk_div) {
        case 2:
            return TMR_CTRL_DIV(TMR_CTRL_DIV_2);
        case 4:
             return TMR_CTRL_DIV(TMR_CTRL_DIV_4);
        case 8:
             return TMR_CTRL_DIV(TMR_CTRL_DIV_8);
        case 1:
        default:
            return TMR_CTRL_DIV(TMR_CTRL_DIV_1);
    }
}

static inline int niiet_pwm_check_clk_div(struct niiet_pwm_priv *priv) {
    switch(priv->clk_div) {
        case 2:
            return 2;
        case 4:
             return 4;
        case 8:
             return 8;
        case 1:
        default:
            return 1;
    }
}

static inline void niiet_pwm_set_clk_div(struct niiet_tmr_regs *regs, int cd) {
    uint32_t ctrl;

    ctrl = regs->CTRL;
    ctrl &= ~TMR_CTRL_DIV(TMR_CTRL_MODE_MASK);
    ctrl |= TMR_CTRL_DIV(cd);
    regs->CTRL = ctrl;
}

static inline void niiet_pwm_tmr_en(struct niiet_pwm_priv *priv) {
    clk_enable((char *)priv->clk_name);
}

static inline void niiet_pwm_set_period_reg(struct niiet_tmr_regs *regs, int p) {
    regs->CAPCOM[0].CAPCOM_VAL = p - 1;
}

static inline void niiet_pwm_outen(struct niiet_tmr_regs *regs, int chan) {
}

static inline void niiet_trm_set_dma(struct niiet_tmr_regs *regs, int ch, int d)  {
}

#else /* VG1T_VERSION != 0 */

static inline uint32_t niiet_pwm_get_clk_div(struct niiet_pwm_priv *priv) {
    return priv->clk_div;
}

static inline int niiet_pwm_check_clk_div(struct niiet_pwm_priv *priv) {
    return priv->clk_div;
}

static inline void niiet_pwm_set_clk_div(struct niiet_tmr_regs *regs, int cd) {
    regs->CLKDIV = cd - 1;
}

static inline void niiet_pwm_tmr_en(struct niiet_pwm_priv *priv) {
    extern int sys_ctrl_enable_tmr(int num) ;
    extern int sys_ctrl_enable_dev(const char *name);

    clk_enable((char *)priv->clk_name);

    sys_ctrl_enable_tmr(priv->idx);
}

static inline void niiet_pwm_set_period_reg(struct niiet_tmr_regs *regs, int p) {
    regs->PERIOD = p - 1;
}

static inline void niiet_pwm_outen(struct niiet_tmr_regs *regs, int chan) {
    regs->CTRL |= TMR_CTRL_OUTEN(chan);
}

static inline void niiet_trm_set_dma(struct niiet_tmr_regs *regs, int ch, int d) {
    int bit;
    if (d == NIIET_TMR_DMA_RX) {
        bit = TMR_CTRL_DMARXSTOP_SHIFT;
        regs->DMA_RXIM |= 0x1;
    } else {
        bit = TMR_CTRL_DMATXSTOP_SHIFT;
        regs->DMA_TXIM |= 0x1;
    }
    regs->CTRL |= (1 << bit);
}

#endif /* VG1T_VERSION == 0*/

static inline void niiet_pwm_init_regs(struct pwm_device *dev) {
    struct niiet_tmr_regs *regs;
    uint32_t ctrl;

    assert(dev);

    regs = (void *)dev->pwmd_desc->pwmd_base_addr;

    ctrl = 0;
    ctrl |= TMR_CTRL_MODE(TMR_CTRL_MODE_STOP);
    regs->CTRL = ctrl;

    niiet_pwm_set_clk_div(regs, niiet_pwm_get_clk_div(dev->pwmd_priv) );
}

static int niiet_pwm_init(struct pwm_device *dev) {
	struct niiet_pwm_priv *priv;
	int i;

	priv = dev->pwmd_priv;

	niiet_pwm_tmr_en(priv);
	niiet_pwm_init_regs(dev);

	for (i = 0; i < NIIET_PWM_CHAN_MAX; i++) {
		if (dev->pwmd_desc->pwmd_avail_chan_mask & (1 << i)) {
			const struct pin_description *pin;

			pin = &priv->pin_desc[i];
			gpio_setup_mode(pin->pd_port, (1 << pin->pd_pin),
			    GPIO_MODE_ALT_SET(pin->pd_func));

			niiet_pwm_outen((void *)dev->pwmd_desc->pwmd_base_addr, i);
		}
		if (dev->pwmd_dma && NIIET_PWM_DMA_EN(dev->pwmd_dma[i])) {
            struct dma_config conf;

            dev->pwmd_dma_dev[i] = dma_dev_by_id(NIIET_PWM_DMA_NUM(dev->pwmd_dma[i]));
            if (dev->pwmd_dma_dev[i]) {
                priv->dma_data[i].ch_num = i;
                priv->dma_data[i].pwm_dev = dev;

                dma_init(dev->pwmd_dma_dev[i]);
			    dma_config(dev->pwmd_dma_dev[i], NIIET_PWM_DMA_CHAN(dev->pwmd_dma[i]), &conf);
			    pwm_dma_config(dev, i, priv->dma_buffer[i], NIIET_PWM_DMA_BUF_SIZE);
            } else {
                log_error("Couldn't find DMA(%d)", NIIET_PWM_DMA_NUM(dev->pwmd_dma[i]));
            }
		} else {
            dev->pwmd_dma_dev[i] = NULL;
        }
	}

	dev->pwmd_base_freq = (SYS_CLOCK / niiet_pwm_check_clk_div(priv));
	dev->pwmd_max_period = (uint64_t)(priv->comp_mask
	                                  * (NSEC_PER_SEC / dev->pwmd_base_freq));

	return 0;
}

static int niiet_pwm_enable(struct pwm_device *dev, uint32_t chan_mask) {
	struct niiet_tmr_regs *regs;
	struct niiet_pwm_priv *priv;
	uint32_t ctrl;

	assert(dev);

	regs = (void *)dev->pwmd_desc->pwmd_base_addr;

	ctrl = regs->CTRL;
	ctrl &= ~TMR_CTRL_MODE(TMR_CTRL_MODE_MASK);
	ctrl |= TMR_CTRL_MODE(TMR_CTRL_MODE_UP);

	for (int i = 0; i < NIIET_PWM_CHAN_MAX; i++) {
		if (!((1 << i) & chan_mask)) {
			continue;
		}
		if (dev->pwmd_dma_dev[i]) {
			priv = dev->pwmd_priv;

			if (priv->dma_flags & NIIET_PWM_DMA_PREPARED) {
				ctrl |= TMR_CTRL_CLR;

				dma_activate(dev->pwmd_dma_dev[i],
				    NIIET_PWM_DMA_CHAN(dev->pwmd_dma[i]));
			}
		}
	}

	regs->CTRL = ctrl;

	return 0;
}

static void niiet_pwm_disable(struct pwm_device *dev, uint32_t chan_mask) {
    struct niiet_tmr_regs *regs;
    uint32_t ctrl;

    (void)chan_mask;

    assert(dev);

    regs = (void *)dev->pwmd_desc->pwmd_base_addr;

    ctrl = regs->CTRL;
    ctrl &= ~TMR_CTRL_MODE(TMR_CTRL_MODE_MASK);
    ctrl |= TMR_CTRL_MODE(TMR_CTRL_MODE_STOP);
    regs->CTRL = ctrl;
}

static int niiet_pwm_set_period(struct pwm_device *dev, int period) {
    struct niiet_tmr_regs *regs;
    struct niiet_pwm_priv *priv;

    assert(dev);

    priv = dev->pwmd_priv;

    if (period != priv->period) {
        priv->lead_ticks = 0;
        priv->period = period;
    }

    regs = (void *)dev->pwmd_desc->pwmd_base_addr;
    niiet_pwm_set_period_reg(regs, period);

    return 0;
}

static int niiet_pwm_set_duty(struct pwm_device *dev, int chan_num, int duty) {
    struct niiet_tmr_regs *regs;
    struct niiet_capcom_reg *capcom_reg;
    uint32_t cap_ctrl;

    assert(dev);

    regs = (void *)dev->pwmd_desc->pwmd_base_addr;
    capcom_reg = &regs->CAPCOM[chan_num];
    cap_ctrl = TMR_CAPCOM_CTRL_OUTMODE(TMR_CAPCOM_CTRL_OUTMODE_RESET_SET);
    capcom_reg->CAPCOM_CTRL = cap_ctrl;
    capcom_reg->CAPCOM_VAL = duty - 1;

    return 0;
}

static int niiet_pwm_dma_callback(struct dma_req *req, void *data, int res) {
    struct niiet_pwm_dma_data *dma_data;
    struct pwm_device *dev;
    struct niiet_pwm_priv *priv;
    int chan;

    if (data == NULL) {
        log_error("niiet_pwm_dma_callback data == NULL");
        return 0;
    }

    dma_data = data;

    dev = dma_data->pwm_dev;
    chan = dma_data->ch_num;
    priv = dev->pwmd_priv;

    niiet_pwm_disable(dev, 1 << chan);
    (void)chan;
    log_debug("niiet_pwm_dma_callback pwm%d chan%d", dev->pwmd_id, chan);

    priv->dma_flags &= ~NIIET_PWM_DMA_PREPARED;

    return 0;
}

#define MODE_ARRAY_SET_RESET 0

static int niiet_pwm_set_duty_array(struct pwm_device *dev, int chan_num,
    int duty_ns[], int size) {
	struct niiet_tmr_regs *regs;
	struct niiet_capcom_reg *capcom_reg;
	uint32_t cap_ctrl;
    struct niiet_pwm_priv *priv;
	struct dma_req req = {0};
    char dma_type[32];

	assert(dev);

	if (!dev->pwmd_dma_dev[chan_num]) {
		return 0;
	}
    
	priv = dev->pwmd_priv;

    if (priv->dma_flags & NIIET_PWM_DMA_PREPARED ) {
        return 0;
    }

    niiet_pwm_disable(dev, 1 << chan_num);

	regs = (void *)dev->pwmd_desc->pwmd_base_addr;
	capcom_reg = &regs->CAPCOM[chan_num];
#if MODE_ARRAY_SET_RESET
	cap_ctrl = TMR_CAPCOM_CTRL_OUTMODE(TMR_CAPCOM_CTRL_OUTMODE_SET_RESET);
#else
    cap_ctrl = TMR_CAPCOM_CTRL_OUTMODE(TMR_CAPCOM_CTRL_OUTMODE_RESET_SET);
#endif /* MODE_ARRAY_SET_RESET */
	capcom_reg->CAPCOM_CTRL = cap_ctrl;

    niiet_trm_set_dma(regs, chan_num, NIIET_TMR_DMA_TX);

    snprintf(dma_type, sizeof(dma_type), DMA_TYPE_TMR "%d", dev->pwmd_id);

	/* FIXME for debugging DSHOT */
	if (size == 19) {
#if MODE_ARRAY_SET_RESET
		size = 16;
		priv->lead_ticks = 30;
        duty_ns[16] = priv->period + 1;
#else
        size = 17;
        priv->lead_ticks = priv->period - duty_ns[18] - 2;
        duty_ns[16] = priv->lead_ticks;
		duty_ns[17] = priv->lead_ticks;
#endif /* MODE_ARRAY_SET_RESET */
		for (int i = 0; i < 16; i++) {
			duty_ns[i] += priv->lead_ticks;
		}

	}

    req.dr_callback = niiet_pwm_dma_callback;
    req.dr_data = &priv->dma_data[chan_num];
#if  VG1T_VERSION != 0
#if MODE_ARRAY_SET_RESET
    capcom_reg->CAPCOM_VAL = priv->lead_ticks;

    capcom_reg->CAPCOM_VAL1 = duty_ns[0];
	req.dr_dest = (uintptr_t)(void *)&capcom_reg->CAPCOM_VAL1;
#else
    capcom_reg->CAPCOM_VAL1 = priv->lead_ticks;

    capcom_reg->CAPCOM_VAL = duty_ns[0];
	req.dr_dest = (uintptr_t)(void *)&capcom_reg->CAPCOM_VAL;
#endif /* MODE_ARRAY_SET_RESET */
#endif /* VG1T_VERSION != 0*/

	req.dr_src = (uintptr_t)(void *)&duty_ns[1];
	req.dr_src_width = 4;
	req.dr_src_inc = 4;
	req.dr_src_type = dma_get_type(dev->pwmd_dma_dev[chan_num], DMA_TYPE_MEM);
	req.dr_dest_width = 4;
	req.dr_dest_inc = 0;
	req.dr_dest_type = dma_get_type(dev->pwmd_dma_dev[chan_num], dma_type);
	req.dr_size = size * 4;
	dma_transfer(dev->pwmd_dma_dev[chan_num], NIIET_PWM_DMA_CHAN(dev->pwmd_dma[chan_num]), &req);

    priv->dma_flags |= NIIET_PWM_DMA_PREPARED;

	return 0;
}

struct pwm_ops niiet_pwm_ops = {
    .pwmo_init   = niiet_pwm_init,
    .pwmo_set_period = niiet_pwm_set_period,
    .pwmo_set_duty = niiet_pwm_set_duty,
    .pwmo_set_duty_array = niiet_pwm_set_duty_array,
    .pwmo_enable = niiet_pwm_enable,
    .pwmo_disable = niiet_pwm_disable
};