/**
 * @file
 * @brief MPU6500 motion sensor interface.
 * @author Dmitrii Piliuk
 * @version
 * @date 28.10.2026
 */

#ifndef DRIVERS_SENSORS_MPU6500_H_
#define DRIVERS_SENSORS_MPU6500_H_

#include <stdbool.h>
#include <stdint.h>

struct mpu6500_sample {
	int16_t accel[3];
	int16_t gyro[3];
	int16_t temperature;
};

struct mpu6500_fast_result {
	unsigned int frames;
	unsigned int elapsed_us;
	unsigned int frame_rate_hz;
};

struct mpu6500_fifo_result {
	struct mpu6500_sample last_sample;
	unsigned int frames;
	unsigned int temperature_reads;
	unsigned int temperature_read_errors;
	unsigned int temperature_resets;
	unsigned int backlog_resets;
	unsigned int max_fifo_frames;
	int16_t rejected_temperature;
	int16_t reference_temperature;
};

extern int mpu6500_init(void);
extern int mpu6500_start_sampling(void);
extern int mpu6500_read_sample(struct mpu6500_sample *sample);

extern int mpu6500_test_fast_sampling(struct mpu6500_fast_result *result);

extern int mpu6500_test_fifo(bool fast, struct mpu6500_fifo_result *result);

#endif /* DRIVERS_SENSORS_MPU6500_H_ */
