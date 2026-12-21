/**
 * @file
 * @brief MPU6500 register access over SPI.
 * @author Dmitrii Piliuk
 * @version
 * @date 28.10.2026
 */

#include <errno.h>
#include <stdint.h>
#include <string.h>

#include <drivers/spi.h>
#include <framework/mod/options.h>
#include <kernel/thread/sync/mutex.h>

#include "mpu6500_transfer.h"

#define MPU6500_TEMP_OUT_H  0x41
#define MPU6500_FIFO_COUNTH 0x72
#define MPU6500_FIFO_R_W    0x74
#define MPU6500_SPI_READ    0x80
#define MPU6500_SPI_LOW_HZ  1000000
#define MPU6500_SPI_HIGH_HZ 20000000

static struct spi_device *mpu6500_spi_dev;
static struct mutex mpu6500_spi_lock = MUTEX_INIT(mpu6500_spi_lock);

static int mpu6500_spi_setup(void) {
	struct spi_device *dev;
	int ret;

	mpu6500_spi_dev = NULL;
	dev = spi_dev_by_id(OPTION_GET(NUMBER, spi_bus));
	if (!dev || !dev->spid_spi_cntl) {
		return -ENODEV;
	}

	if (dev->spid_speed_low_hz > MPU6500_SPI_LOW_HZ
	    || dev->spid_speed_high_hz > MPU6500_SPI_HIGH_HZ
	    || (dev->spid_speed_high_hz && !dev->spid_speed_low_hz)) {
		return -EINVAL;
	}
	if (dev->spid_speed_low_hz) {
		ret = spi_set_speed(dev, SPI_SPEED_LOW);
		if (ret) {
			return ret;
		}
	}

	dev->spid_flags = SPI_CS_MODE(SPI_MODE_0)
	    | SPI_CS_ACTIVE | SPI_CS_INACTIVE;
	ret = spi_set_master_mode(dev);
	if (ret) {
		return ret;
	}
	ret = spi_select(dev, OPTION_GET(NUMBER, spi_cs));
	if (ret) {
		return ret;
	}
	mpu6500_spi_dev = dev;
	return 0;
}

int mpu6500_hw_init(void) {
	int ret = mutex_lock(&mpu6500_spi_lock);

	if (ret) {
		return ret;
	}
	ret = mpu6500_spi_setup();
	mutex_unlock(&mpu6500_spi_lock);
	return ret;
}

static int mpu6500_transfer(uint8_t *tx, uint8_t *rx, int size,
    bool high_speed) {
	struct spi_device *dev;
	int ret = mutex_lock(&mpu6500_spi_lock);

	if (ret) {
		return ret;
	}
	dev = mpu6500_spi_dev;
	if (!dev) {
		ret = -ENODEV;
		goto out;
	}

	high_speed = high_speed && dev->spid_speed_high_hz;
	if (high_speed) {
		ret = spi_set_speed(dev, SPI_SPEED_HIGH);
		if (ret) {
			goto out;
		}
	}
	ret = spi_transfer(dev, tx, rx, size);
	if (high_speed) {
		spi_set_speed(dev, SPI_SPEED_LOW);
	}

out:
	mutex_unlock(&mpu6500_spi_lock);
	return ret;
}

int mpu6500_readb(uint8_t reg, uint8_t *value) {
	uint8_t tx[2] = {reg | MPU6500_SPI_READ, 0};
	uint8_t rx[2];
	int ret;

	if (!value || reg > 0x7f) {
		return -EINVAL;
	}
	/* Keep CS active across the register address and the returned byte. */
	ret = mpu6500_transfer(tx, rx, sizeof(tx), false);
	if (ret) {
		return ret;
	}
	*value = rx[1];
	return 0;
}

int mpu6500_writeb(uint8_t reg, uint8_t value) {
	uint8_t tx[2] = {reg, value};
	uint8_t rx[2];

	return mpu6500_transfer(tx, rx, sizeof(tx), false);
}

int mpu6500_read_sample_bytes(uint8_t data[MPU6500_SAMPLE_SIZE]) {
	uint8_t tx[1 + MPU6500_SAMPLE_SIZE] = {
	    MPU6500_ACCEL_XOUT_H | MPU6500_SPI_READ,
	};
	uint8_t rx[sizeof(tx)];
	int ret;

	/* Only the measurement registers are read at the high speed. */
	ret = mpu6500_transfer(tx, rx, sizeof(tx), true);
	if (ret) {
		return ret;
	}
	memcpy(data, &rx[1], MPU6500_SAMPLE_SIZE);
	return 0;
}

int mpu6500_read_fifo_count(unsigned int *bytes) {
	uint8_t tx[] = {MPU6500_FIFO_COUNTH | MPU6500_SPI_READ, 0, 0};
	uint8_t rx[sizeof(tx)];
	int ret = mpu6500_transfer(tx, rx, sizeof(tx), false);

	if (!ret) {
		*bytes = (unsigned int)rx[1] << 8 | rx[2];
	}
	return ret;
}

int mpu6500_read_fifo(uint8_t *data, unsigned int frames, bool fast) {
	uint8_t tx[1 + MPU6500_FIFO_BURST_SIZE] = {
	    MPU6500_FIFO_R_W | MPU6500_SPI_READ,
	};
	uint8_t rx[sizeof(tx)];
	unsigned int bytes = frames * MPU6500_SAMPLE_SIZE;
	int ret;

	if (!frames || frames > MPU6500_FIFO_BURST_FRAMES) {
		return -EINVAL;
	}
	ret = mpu6500_transfer(tx, rx, 1 + bytes, fast);
	if (!ret) {
		memcpy(data, &rx[1], bytes);
	}
	return ret;
}

int mpu6500_read_temperature(int16_t *value) {
	uint8_t tx[] = {MPU6500_TEMP_OUT_H | MPU6500_SPI_READ, 0, 0};
	uint8_t rx[sizeof(tx)];
	int ret = mpu6500_transfer(tx, rx, sizeof(tx), false);

	if (!ret) {
		*value = (int16_t)((uint16_t)rx[1] << 8 | rx[2]);
	}
	return ret;
}
