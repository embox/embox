/**
 * @file
 * @brief 
 *
 * @date 11.06.2025
 * @author Anton Bondarev
 */

#include <errno.h>

#include <stdlib.h>
#include <inttypes.h>
#include <string.h>
#include <unistd.h>
#include <stdio.h>

#include <drivers/pwm.h>
#include <drivers/motor.h>

#include "dshot.h"

ARRAY_SPREAD_DECLARE(struct motor_dev *, __motor_device_registry);

static uint16_t dshot_prepare_packet(uint16_t value, int telemetry) {
	uint16_t frame;
	uint16_t crc;

	frame = (value << 1) | (telemetry ? 1 : 0);

	crc = (frame ^ (frame >> 4) ^ (frame >> 8)) & 0x0F;
	frame = (frame << 4) | crc;

	return frame;
}

static void print_usage(void) {
	printf("Usage:\n");
	printf("\tdshot [-h] - print usage\n");
	printf("\tdshot -i - Print info of dshot devices\n");
	printf("\tdshot <command> <data (11 + 1 bits)> -m motor_id\n");	
}

static int dshot_beep_send(struct motor_dev *motor_dev, int beep_num) {
	uint16_t frame;
	struct motor_msg msg = {0};
	uint16_t cmd;
	switch(beep_num) {
		case 1:
			cmd = DSHOT_CMD_BEEP1;
		break;
		case 2:
			cmd = DSHOT_CMD_BEEP2;
		break;
		case 3:
			cmd = DSHOT_CMD_BEEP3;
			break;
		default:
			return -1;
	}

	frame = dshot_prepare_packet(cmd, 0);
	msg.mm_buf = &frame;
	msg.mm_len = 2;

	motor_send_msg(motor_dev, &msg);

	return 0;
}

static int dshot_test_const(struct motor_dev *motor_dev, int val, int telem) {
	uint16_t frame;
	struct motor_msg msg = {0};

	if (val < 0 || val > 2047) {
		return -1;
	}

	frame = dshot_prepare_packet(val, telem);

	msg.mm_buf = &frame;
	msg.mm_len = 2;
	for (int i = 0; i < 1000; i++) {
		motor_send_msg(motor_dev, &msg);
		usleep(100000); /* 10 Hz */
	}

	return 0;
}

static int dshot_all_motors_test_const(uint32_t m_mask, int val, int telem) {
	uint16_t frame;
	struct motor_msg msg = {0};
	struct motor_dev *motor_dev;

	if (val < 0 || val > 2047) {
		return -1;
	}

	frame = dshot_prepare_packet(val, telem);

	msg.mm_buf = &frame;
	msg.mm_len = 2;
	for (int i = 0; i < 1000; i++) {
		for(int m = 0; m < 4; m++) {
			if (m_mask & (1 << m)) {
				motor_dev = motor_dev_by_id(m + 1);
				if (motor_dev) {
					motor_send_msg(motor_dev, &msg);
				}
			}
		}
		usleep(100000); /* 10 Hz */
	}

	return 0;
}

static void print_pwm_list(void) {
	struct motor_dev *dev;

	printf("motor's list:\n");
	array_spread_foreach(dev, __motor_device_registry) {
		printf("motor(%d): pwm(%d) chan(%d) period(%d nS)\n", dev->md_id,
						dev->md_pwm_id, dev->md_pwm_chan, dev->md_period);
	}
}


int main(int argc, char **argv) {
	int opt;
	struct motor_dev *motor_dev = NULL;
	int id = -1;
	int mask = 0;

	if (argc == 1) {
		print_usage();
		return 0;
	}

	while (-1 != (opt = getopt(argc, argv, "him:M:"))) {
		switch (opt) {
		case '?':
			printf("Invalid command line option\n");
			/* FALLTHROUGH */
		case 'h':
			print_usage();
			return 0;
		case 'i':
			print_pwm_list();
			return 0;
		case 'm':
			id = strtol(optarg, NULL, 10);
			break;
		case 'M':
			mask = strtol(optarg, NULL, 16);
			break;
		default:
			print_usage();
			return 0;
		}
	}

	if (id == -1 && mask == 0) {
		printf("Setup motors (PWM ID or PWM mask)\n");
		print_usage();
		return 0;
	}

	if (id != -1) {
		motor_dev = motor_dev_by_id(id);
		if (motor_dev == NULL) {
			printf("Invalid PWM ID %d\n", id);
			print_pwm_list();
			return -EINVAL;
		}

		if (!motor_dev->md_pwm_dev->pwmd_period) {
			printf("Setup PWM period for %d\n", motor_dev->md_pwm_id);
			return 0;
		}
	}

	if (0 == strncmp(argv[1], "beep", 4)) {
		if (motor_dev) {
			dshot_beep_send(motor_dev, argv[1][4]);
		}
		return 0;
	}

	if (0 == strcmp(argv[1], "test_const")) {
		int val = atoi(argv[2]);
		if (mask) {
			dshot_all_motors_test_const(0xf, val, 0);
		} else {
			dshot_test_const(motor_dev, val, 0);
		}
		return 0;
	}

	return 0;
}
