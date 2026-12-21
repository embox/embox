#ifndef MPU6500_TRANSFER_H_
#define MPU6500_TRANSFER_H_

#include <stdbool.h>
#include <stdint.h>

#define MPU6500_ACCEL_XOUT_H 0x3b
#define MPU6500_SAMPLE_SIZE  14
#define MPU6500_FIFO_BURST_FRAMES 8
#define MPU6500_FIFO_BURST_SIZE (MPU6500_FIFO_BURST_FRAMES * MPU6500_SAMPLE_SIZE)

extern int mpu6500_hw_init(void);
extern int mpu6500_readb(uint8_t reg, uint8_t *value);

extern int mpu6500_writeb(uint8_t reg, uint8_t value);
extern int mpu6500_read_sample_bytes(uint8_t data[MPU6500_SAMPLE_SIZE]);

extern int mpu6500_read_fifo_count(unsigned int *bytes);
extern int mpu6500_read_fifo(uint8_t *data, unsigned int frames, bool fast);
extern int mpu6500_read_temperature(int16_t *value);

#endif /* MPU6500_TRANSFER_H_ */
