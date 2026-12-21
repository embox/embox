/**
 * @file
 * @brief Initialize and read the MPU6500 motion sensor.
 * @author Dmitrii Piliuk
 * @version
 * @date 28.10.2026
 */

#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <unistd.h>

#include <kernel/time/ktime.h>
#include <util/log.h>

#include "mpu6500.h"
#include "mpu6500_transfer.h"

#define MPU6500_SMPLRT_DIV     0x19
#define MPU6500_CONFIG         0x1a
#define MPU6500_GYRO_CONFIG    0x1b
#define MPU6500_ACCEL_CONFIG2  0x1d
#define MPU6500_FIFO_EN        0x23

#define MPU6500_FIFO_STOP_ON_FULL (1 << 6)
#define MPU6500_GYRO_FCHOICE_MASK 0x03
#define MPU6500_ACCEL_FCHOICE_B   (1 << 3)
#define MPU6500_FIFO_MOTION_TEMP  0xf8
#define MPU6500_FIFO_ENABLE       (1 << 6)
#define MPU6500_FIFO_RESET        (1 << 2)
#define MPU6500_FIFO_CAPACITY     512
#define MPU6500_FAST_WINDOW_NS    (3 * NSEC_PER_MSEC)
#define MPU6500_FIFO_TEST_NS      (10LL * NSEC_PER_SEC)
#define MPU6500_FIFO_BACKLOG      32
#define MPU6500_FIFO_SALVAGE      24
#define MPU6500_TEMP_CACHE_LIMIT  400
#define MPU6500_TEMP_REJECT_LIMIT 800
#define MPU6500_GYRO_DLPF_188HZ   0x01
#define MPU6500_ACCEL_DLPF_218HZ  0x01

#define MPU6500_USER_CTRL      0x6a
#define MPU6500_PWR_MGMT_1     0x6b
#define MPU6500_PWR_MGMT_2     0x6c
#define MPU6500_I2C_IF_DIS    (1 << 4)
#define MPU6500_CLKSEL_AUTO    0x01
#define MPU6500_WHO_AM_I       0x75
#define MPU6500_WHO_AM_I_VALUE 0x70

static void mpu6500_identification_diagnostics(void) {
	static const uint8_t regs[] = {0x75, 0x75, 0x75, 0x6b, 0x6c};
	uint8_t value;
	unsigned int i;
	int ret;

	/* Read-only diagnostics: repeated ID and power-management registers. */
	for (i = 0; i < sizeof(regs) / sizeof(regs[0]); i++) {
		ret = mpu6500_readb(regs[i], &value);
		if (ret) {
			log_error("MPU6500 register 0x%02x read failed: %d", regs[i], ret);
			return;
		}
		log_info("MPU6500 diagnostic register 0x%02x = 0x%02x",
		    regs[i], value);
	}
}

int mpu6500_init(void) {
	uint8_t value;
	int ret;

	ret = mpu6500_hw_init();
	if (ret) {
		log_error("MPU6500 SPI initialization failed: %d", ret);
		return ret;
	}

	ret = mpu6500_readb(MPU6500_WHO_AM_I, &value);
	if (ret) {
		log_error("MPU6500 WHO_AM_I read failed: %d", ret);
		return ret;
	}

	log_info("MPU6500 WHO_AM_I = 0x%02x", value);
	if (value != MPU6500_WHO_AM_I_VALUE) {
		log_error("MPU6500 device ID mismatch: expected 0x%02x, got 0x%02x",
		    MPU6500_WHO_AM_I_VALUE, value);
		mpu6500_identification_diagnostics();
		return -ENODEV;
	}

	return 0;
}

int mpu6500_start_sampling(void) {
	int ret;

	ret = mpu6500_writeb(MPU6500_USER_CTRL, MPU6500_I2C_IF_DIS);
	if (ret) {
		return ret;
	}
	ret = mpu6500_writeb(MPU6500_PWR_MGMT_1, MPU6500_CLKSEL_AUTO);
	if (ret) {
		return ret;
	}
	ret = mpu6500_writeb(MPU6500_PWR_MGMT_2, 0);
	if (ret) {
		return ret;
	}

	/* Allow the gyroscope and accelerometer to stabilize after wake-up. */
	return usleep(100000);
}

static int16_t mpu6500_decode(const uint8_t *data) {
	return (int16_t)((uint16_t)data[0] << 8 | data[1]);
}

static void mpu6500_decode_sample(const uint8_t *data,
    struct mpu6500_sample *sample) {
	for (int axis = 0; axis < 3; axis++) {
		sample->accel[axis] = mpu6500_decode(&data[2 * axis]);
		sample->gyro[axis] = mpu6500_decode(&data[8 + 2 * axis]);
	}
	sample->temperature = mpu6500_decode(&data[6]);
}

int mpu6500_read_sample(struct mpu6500_sample *sample) {
	uint8_t data[MPU6500_SAMPLE_SIZE];
	int ret;

	if (!sample) {
		return -EINVAL;
	}
	ret = mpu6500_read_sample_bytes(data);
	if (ret) {
		return ret;
	}

	mpu6500_decode_sample(data, sample);
	return 0;
}

static int mpu6500_reset_fifo(void) {
	int ret = mpu6500_writeb(MPU6500_FIFO_EN, 0);

	if (!ret) {
		ret = mpu6500_writeb(MPU6500_USER_CTRL, MPU6500_I2C_IF_DIS);
	}
	if (!ret) {
		ret = mpu6500_writeb(MPU6500_USER_CTRL,
		    MPU6500_I2C_IF_DIS | MPU6500_FIFO_RESET);
	}
	if (!ret) {
		ret = mpu6500_writeb(MPU6500_USER_CTRL,
		    MPU6500_I2C_IF_DIS | MPU6500_FIFO_ENABLE);
	}
	if (!ret) {
		ret = mpu6500_writeb(MPU6500_FIFO_EN, MPU6500_FIFO_MOTION_TEMP);
	}
	return ret;
}

static int mpu6500_count_fast_frames(struct mpu6500_fast_result *result) {
	time64_t start, elapsed;
	unsigned int bytes;
	int ret;

	/* A 512-byte FIFO fills in under 5 ms at 8 kHz with 14-byte frames. */
	start = ktime_get_ns();
	do {
		elapsed = ktime_get_ns() - start;
	} while (elapsed < MPU6500_FAST_WINDOW_NS);
	ret = mpu6500_writeb(MPU6500_FIFO_EN, 0);
	if (ret) {
		return ret;
	}
	elapsed = ktime_get_ns() - start;

	ret = mpu6500_read_fifo_count(&bytes);
	if (ret) {
		return ret;
	}
	if (bytes > MPU6500_FIFO_CAPACITY - MPU6500_SAMPLE_SIZE) {
		return -EOVERFLOW;
	}
	if (!bytes || bytes % MPU6500_SAMPLE_SIZE || elapsed <= 0) {
		return -EIO;
	}

	result->frames = bytes / MPU6500_SAMPLE_SIZE;
	result->elapsed_us = elapsed / NSEC_PER_USEC;
	result->frame_rate_hz = (time64_t)result->frames * NSEC_PER_SEC / elapsed;
	return 0;
}

static const uint8_t fifo_config_regs[] = {
    MPU6500_SMPLRT_DIV, MPU6500_CONFIG, MPU6500_GYRO_CONFIG,
    MPU6500_ACCEL_CONFIG2, MPU6500_FIFO_EN,
};

static int mpu6500_restore_fifo(const uint8_t *saved, int status) {
	int ret = mpu6500_writeb(MPU6500_USER_CTRL, MPU6500_I2C_IF_DIS);

	if (!status) {
		status = ret;
	}
	for (unsigned int i = 0; i < sizeof(fifo_config_regs); i++) {
		ret = mpu6500_writeb(fifo_config_regs[i], saved[i]);
		if (!status) {
			status = ret;
		}
	}
	return status;
}

static int mpu6500_configure_fifo(bool fast, uint8_t *saved) {
	uint8_t settings[] = {
	    0,
	    MPU6500_FIFO_STOP_ON_FULL | (fast ? 0 : MPU6500_GYRO_DLPF_188HZ),
	    0,
	    fast ? MPU6500_ACCEL_FCHOICE_B : MPU6500_ACCEL_DLPF_218HZ,
	};
	int ret;

	for (unsigned int i = 0; i < sizeof(fifo_config_regs); i++) {
		ret = mpu6500_readb(fifo_config_regs[i], &saved[i]);
		if (ret) {
			return ret;
		}
	}
	settings[2] = saved[2] & ~MPU6500_GYRO_FCHOICE_MASK;
	for (unsigned int i = 0; i < sizeof(settings); i++) {
		ret = mpu6500_writeb(fifo_config_regs[i], settings[i]);
		if (ret) {
			return mpu6500_restore_fifo(saved, ret);
		}
	}
	ret = usleep(10000);
	if (!ret) {
		ret = mpu6500_reset_fifo();
	}
	return ret ? mpu6500_restore_fifo(saved, ret) : 0;
}

int mpu6500_test_fast_sampling(struct mpu6500_fast_result *result) {
	uint8_t saved[sizeof(fifo_config_regs)];
	int ret;

	if (!result) {
		return -EINVAL;
	}
	ret = mpu6500_configure_fifo(true, saved);
	if (ret) {
		return ret;
	}
	return mpu6500_restore_fifo(saved, mpu6500_count_fast_frames(result));
}

static bool mpu6500_check_temperature(int16_t temp, int16_t *reference,
    struct mpu6500_fifo_result *result) {
	if (abs(temp - *reference) < MPU6500_TEMP_CACHE_LIMIT) {
		return true;
	}

	/* Match the ArduPilot FIFO check against the live temperature register. */
	result->temperature_reads++;
	if (mpu6500_read_temperature(reference)) {
		result->temperature_read_errors++;
	}
	return abs(temp - *reference) < MPU6500_TEMP_REJECT_LIMIT;
}

static int mpu6500_drain_fifo(bool fast, int16_t *reference,
    struct mpu6500_fifo_result *result) {
	uint8_t data[MPU6500_FIFO_BURST_SIZE];
	unsigned int bytes, frames;
	bool backlog;
	int ret = mpu6500_read_fifo_count(&bytes);

	if (ret) {
		return ret;
	}
	if (bytes > MPU6500_FIFO_CAPACITY) {
		return -EIO;
	}
	frames = bytes / MPU6500_SAMPLE_SIZE;
	if (frames > result->max_fifo_frames) {
		result->max_fifo_frames = frames;
	}
	backlog = frames > MPU6500_FIFO_BACKLOG;
	if (backlog) {
		frames = MPU6500_FIFO_SALVAGE;
	}
	while (frames) {
		unsigned int batch = frames < MPU6500_FIFO_BURST_FRAMES
		    ? frames : MPU6500_FIFO_BURST_FRAMES;

		ret = mpu6500_read_fifo(data, batch, fast);
		if (ret) {
			return ret;
		}
		for (unsigned int i = 0; i < batch; i++) {
			const uint8_t *frame = &data[i * MPU6500_SAMPLE_SIZE];
			int16_t temp = mpu6500_decode(&frame[6]);

			if (!mpu6500_check_temperature(temp, reference, result)) {
				result->temperature_resets++;
				result->rejected_temperature = temp;
				result->reference_temperature = *reference;
				return mpu6500_reset_fifo();
			}
			mpu6500_decode_sample(frame, &result->last_sample);
			result->frames++;
		}
		frames -= batch;
	}
	if (backlog) {
		result->backlog_resets++;
		return mpu6500_reset_fifo();
	}
	return 0;
}

int mpu6500_test_fifo(bool fast, struct mpu6500_fifo_result *result) {
	uint8_t saved[sizeof(fifo_config_regs)];
	int16_t reference = 0;
	time64_t start;
	int ret;

	if (!result) {
		return -EINVAL;
	}
	*result = (struct mpu6500_fifo_result){0};
	ret = mpu6500_configure_fifo(fast, saved);
	if (ret) {
		return ret;
	}

	start = ktime_get_ns();
	do {
		ret = mpu6500_drain_fifo(fast, &reference, result);
		if (ret) {
			break;
		}
		ret = usleep(1000);
	} while (!ret && ktime_get_ns() - start < MPU6500_FIFO_TEST_NS);

	if (!ret && !result->frames) {
		ret = -EIO;
	}
	return mpu6500_restore_fifo(saved, ret);
}
