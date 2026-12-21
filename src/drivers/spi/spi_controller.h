/**
 * @file spi.h
 * @brief
 * @author Denis Deryugin <deryugin.denis@gmail.com>
 * @version
 * @date 03.12.2018
 */

#ifndef DRIVERS_SPI_CONTROLLER_H_
#define DRIVERS_SPI_CONTROLLER_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <drivers/char_dev.h>

#include <lib/libds/array_spread.h>
#include <util/macro.h>


struct spi_controller_ops;
struct spi_device;
struct pin_description;

#define SPIC_PIN_SCLK_IDX   0
#define SPIC_PIN_MISO_IDX   1 /* Master In Slave Out */
#define SPIC_PIN_MOSI_IDX   2 /* Master Out Slave In */

#define SPIC_PIN_RX_IDX     SPIC_PIN_MISO_IDX
#define SPIC_PIN_TX_IDX     SPIC_PIN_MOSI_IDX

struct spi_device;
struct spi_controller {
	struct char_dev cdev;

	uint32_t flags;
	bool is_master;
	int bits_per_word;
	/* Last applied request in Hz. Reset to zero on restoring defaults. */
	uint32_t spic_speed_hz;

	struct spi_controller_ops    *spic_ops;
	void                         *spic_priv;

	struct spi_device            *spic_active_dev;
	int                           spic_bus_num;
	uintptr_t                     spic_label;
	const struct pin_description *spic_pins;
};

struct spi_controller_ops {
	int (*init)(struct spi_controller *dev);
	int (*select)(struct spi_controller *dev, int cs);
	int (*set_mode)(struct spi_controller *dev, bool is_master);
	int (*transfer)(struct spi_controller *dev, uint8_t *in, uint8_t *out, int cnt);
	/* Select an SCLK <= hz, or restore the default for zero.
	 * On error leave the current speed intact. */
	int (*set_speed)(struct spi_controller *dev, uint32_t hz);
};

extern struct spi_controller *spi_controller_by_id(int id);
extern int spi_controller_id(struct spi_controller *dev);

extern const struct char_dev_ops __spi_cdev_ops;

#define SPI_CONTROLLER_DEF(name, ops, dev_priv, idx, pins)                    \
	struct spi_controller MACRO_CONCAT(spi_controller, idx) = {               \
	    .cdev = CHAR_DEV_INIT(MACRO_STRING(name), &__spi_cdev_ops),           \
	    .spic_ops = ops,                                                      \
	    .spic_priv = dev_priv,                                                \
	    .spic_bus_num = idx,                                                  \
	    .spic_pins = NULL,                                                    \
	};                                                                        \
	CHAR_DEV_REGISTER((struct char_dev *)&MACRO_CONCAT(spi_controller, idx)); \
	ARRAY_SPREAD_DECLARE(struct spi_controller *, __spi_controller_registry); \
	ARRAY_SPREAD_ADD(__spi_controller_registry,                               \
	    &MACRO_CONCAT(spi_controller, idx))

#endif /* DRIVERS_SPI_CONTROLLER_H_ */
