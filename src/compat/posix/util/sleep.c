/**
 * @file
 *
 * @date 12.12.12
 * @author Alexander Kalmuk
 */

#include <errno.h>
#include <unistd.h>
#include <kernel/time/ktime.h>
#include <sys/types.h>
#include <time.h>

int usleep(useconds_t usec) {
	int res;

	if ((usec != 0) && (usec < USEC_PER_MSEC)) {
		// FIXME now usleep(>0) just sleep at list 1mS
		usec = USEC_PER_MSEC;
	}

	res = ksleep(usec / USEC_PER_MSEC);
	if (res < 0) {
		SET_ERRNO(-res);
		return -1;
	}

	return res;
}

int sleep(unsigned int seconds) {
	return usleep(seconds * USEC_PER_SEC);
}
