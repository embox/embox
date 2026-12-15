
#define HSECLK_VAL    27000000UL
// #define HSECLK_VAL    16000000UL

/* HSECLK_VAL = 27 MHz */
#define SYSTEM_FREQ  150000000UL
// #define SYSTEM_FREQ  180000000UL
// #define SYSTEM_FREQ  202500000UL

/* HSECLK_VAL = 16 MHz */
// #define SYSTEM_FREQ  204000000UL

#include <niiet_k1921vg1t_dev.conf.h>

CONFIG {
	uarts[0].status = ENABLED;
}
