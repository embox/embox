/**
 * @file
 * @brief Check MPU6500 identification and optionally read measurements.
 * @author Dmitrii Piliuk
 * @version
 * @date 28.10.2026
 */

#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include <drivers/sensors/mpu6500.h>

static int test_fast_sampling(void) {
	struct mpu6500_fast_result result;
	int ret = mpu6500_test_fast_sampling(&result);

	if (ret) {
		printf("MPU6500 fast sampling test failed: %d\n", ret);
		return ret;
	}
	printf("FIFO: %u frames in %u us (~%u Hz)\n",
	    result.frames, result.elapsed_us, result.frame_rate_hz);
	printf("Configured sensor rates: gyro 8000 Hz, accel 4000 Hz\n");
	return 0;
}

static void print_sample(const struct mpu6500_sample *sample) {
	printf("Accel XYZ: %d %d %d; gyro XYZ: %d %d %d; temperature: %d (raw)\n",
	    sample->accel[0], sample->accel[1], sample->accel[2],
	    sample->gyro[0], sample->gyro[1], sample->gyro[2], sample->temperature);
}

static int test_fifo(bool fast) {
	struct mpu6500_fifo_result result;
	int ret;

	printf("Reading FIFO for 10 s (%s)\n", fast ? "fast sampling" : "1 kHz");
	ret = mpu6500_test_fifo(fast, &result);
	printf("FIFO: %u accepted frames, peak %u, %u backlog resets\n",
	    result.frames, result.max_fifo_frames, result.backlog_resets);
	printf("Temperature: %u refreshes, %u read errors, %u resets\n",
	    result.temperature_reads, result.temperature_read_errors,
	    result.temperature_resets);
	if (result.temperature_resets) {
		printf("Last temperature reset: FIFO %d, register reference %d (raw)\n",
		    result.rejected_temperature, result.reference_temperature);
	}
	if (result.frames) {
		print_sample(&result.last_sample);
	}
	if (ret) {
		printf("MPU6500 FIFO test failed: %d\n", ret);
	}
	return ret;
}

int main(int argc, char **argv) {
	struct mpu6500_sample sample;
	bool loop = argc >= 2 && !strcmp(argv[1], "-l");
	bool fast = argc == 2 && !strcmp(argv[1], "-f");
	int ret;

	if (argc > 3 || (argc == 3 && (!loop || strcmp(argv[2], "-f")))
	    || (argc == 2 && !fast && !loop && strcmp(argv[1], "-s"))) {
		printf("Usage: mpu6500 [-s | -f | -l [-f]]\n");
		return -EINVAL;
	}

	ret = mpu6500_init();

	if (ret) {
		printf("MPU6500 identification failed: %d\n", ret);
		return ret;
	}
	printf("MPU6500 detected\n");
	if (argc == 1) {
		return 0;
	}

	ret = mpu6500_start_sampling();
	if (ret) {
		printf("MPU6500 sampling setup failed: %d\n", ret);
		return ret;
	}
	if (loop) {
		return test_fifo(argc == 3);
	}
	if (fast) {
		return test_fast_sampling();
	}
	ret = mpu6500_read_sample(&sample);
	if (ret) {
		printf("MPU6500 sampling failed: %d\n", ret);
		return ret;
	}
	print_sample(&sample);
	return 0;
}
