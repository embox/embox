/**
 * @file stm32.c
 * @brief
 * @author Denis Deryugin <deryugin.denis@gmail.com>
 * @version
 * @date 25.12.2019
 */

#include <assert.h>
#include <errno.h>
#include <string.h>

#include "stm32_spi.h"

#include <drivers/gpio.h>
#include <drivers/spi.h>
#include <kernel/irq.h>
#include <util/log.h>

static uint32_t stm32_spi_prescaler(uint16_t div) {
	switch (div) {
	case 2:
		return SPI_BAUDRATEPRESCALER_2;
	case 4:
		return SPI_BAUDRATEPRESCALER_4;
	case 8:
		return SPI_BAUDRATEPRESCALER_8;
	case 32:
		return SPI_BAUDRATEPRESCALER_32;
	case 64:
		return SPI_BAUDRATEPRESCALER_64;
	case 128:
		return SPI_BAUDRATEPRESCALER_128;
	case 256:
		return SPI_BAUDRATEPRESCALER_256;
	case 16:
	default:
		return SPI_BAUDRATEPRESCALER_16;
	}
}

static int stm32_spi_setup(struct stm32_spi *dev, void *instance, bool is_master) {
	SPI_HandleTypeDef *handle = &dev->handle;

	if (handle->Instance) {
		HAL_SPI_DeInit(handle);
	}

	memset(handle, 0, sizeof(*handle));

	handle->Instance               = instance;
	handle->Init.BaudRatePrescaler = stm32_spi_prescaler(dev->clk_div);
	handle->Init.Direction         = SPI_DIRECTION_2LINES;
	handle->Init.CLKPhase          = SPI_PHASE_1EDGE;
	handle->Init.CLKPolarity       = SPI_POLARITY_LOW;
	handle->Init.CRCCalculation    = SPI_CRCCALCULATION_DISABLE;
	handle->Init.CRCPolynomial     = 7;
	if (dev->bits_per_word == 16) {
		handle->Init.DataSize          = SPI_DATASIZE_16BIT;
	} else {
		handle->Init.DataSize          = SPI_DATASIZE_8BIT;
	}
	handle->Init.FirstBit          = SPI_FIRSTBIT_MSB;
	handle->Init.NSS               = SPI_NSS_SOFT;
	handle->Init.TIMode            = SPI_TIMODE_DISABLE;

	if (is_master) {
		handle->Init.Mode      = SPI_MODE_MASTER;
	} else {
		handle->Init.Mode      = SPI_MODE_SLAVE;
	}

	if (HAL_OK != HAL_SPI_Init(handle)) {
		log_error("Failed to init SPI!");
		return -1;
	}

	return 0;
}

int stm32_spi_init(struct stm32_spi *dev, void *instance) {
	return stm32_spi_setup(dev, instance, true);
}

static int stm32_spi_init1(struct spi_controller *dev) {
	if (((struct stm32_spi*)(dev->spic_priv))->hw_init != NULL) {
		return ((struct stm32_spi*)(dev->spic_priv))->hw_init();
	}

	return -1;
}

static int stm32_spi_select(struct spi_controller *dev, int cs) {
	log_debug("NIY");

	return 0;
}

static int stm32_spi_set_mode(struct spi_controller *dev, bool is_master) {
	struct stm32_spi *s = dev->spic_priv;
	SPI_HandleTypeDef *handle = &s->handle;
	void *instance = handle->Instance;

	/* Setup programs the board default prescaler. */
	dev->spic_speed_hz = 0;
	return stm32_spi_setup(s, instance, is_master);
}

#if defined(STM32F4_CUBE) || defined(STM32F7_CUBE)
static int stm32_spi_set_speed(struct spi_controller *ctrl, uint32_t hz) {
	struct stm32_spi *dev = ctrl->spic_priv;
	SPI_HandleTypeDef *handle = &dev->handle;
	uint32_t div = dev->clk_div;
	uint32_t pclk, min_div;
	uint32_t enabled;

	if (handle->State != HAL_SPI_STATE_READY) {
		return -EBUSY;
	}
	if (hz) {
		if (handle->Init.Mode != SPI_MODE_MASTER) {
			return -ENOSUPP;
		}
		/* SPI1/4/5/6 are on APB2, SPI2/3 are on APB1. */
		pclk = (uintptr_t)handle->Instance >= APB2PERIPH_BASE
		    ? HAL_RCC_GetPCLK2Freq() : HAL_RCC_GetPCLK1Freq();
		if (!pclk) {
			return -EIO;
		}
		min_div = 1 + (pclk - 1) / hz;
		if (min_div > 256) {
			return -ERANGE;
		}
		div = 2;
		while (div < min_div) {
			div *= 2;
		}
	}
	if (__HAL_SPI_GET_FLAG(handle, SPI_FLAG_BSY)) {
		return -EBUSY;
	}

	enabled = handle->Instance->CR1 & SPI_CR1_SPE;
	__HAL_SPI_DISABLE(handle);
	handle->Init.BaudRatePrescaler = stm32_spi_prescaler(div);
	MODIFY_REG(handle->Instance->CR1, SPI_CR1_BR,
	    handle->Init.BaudRatePrescaler);
	if (enabled) {
		__HAL_SPI_ENABLE(handle);
	}
	return 0;
}
#endif

static int stm32_spi_transfer(struct spi_controller *dev, uint8_t *inbuf,
		uint8_t *outbuf, int count) {
	int ret;
	struct stm32_spi *priv = dev->spic_priv;
	SPI_HandleTypeDef *handle = &priv->handle;

	if (dev->flags & SPI_CS_ACTIVE && dev->is_master) {
		/* Note: we suppose that there's a single slave device
		 * on the SPI bus, so we lower the same pin all the time */
		gpio_set(priv->nss_port, priv->nss_pin, GPIO_PIN_LOW);
	}

	ret = HAL_SPI_TransmitReceive(handle, inbuf, outbuf, count, 5000);
	if (ret != HAL_OK) {
		log_error("fail %d", ret);
	}

	if (dev->flags & SPI_CS_INACTIVE && dev->is_master) {
		/* Note: we suppose that there's a single slave device
		 * on the SPI bus, so we raise the same pin all the time */
		gpio_set(priv->nss_port, priv->nss_pin, GPIO_PIN_HIGH);
	}

	return ret == HAL_OK ? 0 : -EIO;
}

struct spi_controller_ops stm32_spic_ops = {
	.init     = stm32_spi_init1,
	.select   = stm32_spi_select,
	.set_mode = stm32_spi_set_mode,
	.transfer = stm32_spi_transfer,
#if defined(STM32F4_CUBE) || defined(STM32F7_CUBE)
	.set_speed = stm32_spi_set_speed,
#endif
};

#if 0
void hw_pins_config(struct spi_controller *spi_c) {
	gpio_setup_mode(spi_c->spic_pins[SPIC_PIN_SCLK_IDX].pd_port,
			(1 << spi_c->spic_pins[SPIC_PIN_SCLK_IDX].pd_pin),
			GPIO_MODE_ALT_SET(spi_c->spic_pins[SPIC_PIN_SCLK_IDX].pd_func) |
			GPIO_MODE_OUT_PUSH_PULL | GPIO_MODE_IN_PULL_UP
			// GPIO_MODE_OUT
		);

	gpio_setup_mode(spi_c->spic_pins[SPIC_PIN_TX_IDX].pd_port,
			(1 << spi_c->spic_pins[SPIC_PIN_TX_IDX].pd_pin),
			GPIO_MODE_ALT_SET(spi_c->spic_pins[SPIC_PIN_TX_IDX].pd_func) |
			GPIO_MODE_OUT_PUSH_PULL | GPIO_MODE_IN_PULL_UP
			// GPIO_MODE_OUT
		);

	gpio_setup_mode(spi_c->spic_pins[SPIC_PIN_RX_IDX].pd_port,
			(1 << spi_c->spic_pins[SPIC_PIN_RX_IDX].pd_pin),
			GPIO_MODE_ALT_SET(spi_c->spic_pins[SPIC_PIN_RX_IDX].pd_func) |
			GPIO_MODE_OUT_PUSH_PULL | GPIO_MODE_IN_PULL_UP
			//GPIO_MODE_IN		
		);
}
#endif
