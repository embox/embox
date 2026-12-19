/**
 * @file
 * @brief
 *
 * @author Aleksey Zhmulin
 * @date 16.12.26
 */

#include <errno.h>
#include <stddef.h>
#include <stdio.h>
#include <sys/time.h>
#include <time.h>

#include <framework/test/api.h>
#include <hal/ipl.h>

static void print_usage(void) {
	printf("Usage: test_exec_time <test_name>\n");
}

int main(int argc, char **argv) {
	const struct test_suite *test;
	struct timespec ts_before;
	struct timespec ts_after;
	struct timespec ts_res;
	ipl_t ipl;
	int ret;

	if (argc != 2) {
		print_usage();
		return -ENOENT;
	}

	test = test_lookup(argv[1]);
	if (test == NULL) {
		print_usage();
		return -ENOENT;
	}

	/* Run the test with disabled interrupts */
	ipl = ipl_save();
	{
		clock_gettime(CLOCK_MONOTONIC, &ts_before);
		ret = test_suite_run(test);
		clock_gettime(CLOCK_MONOTONIC, &ts_after);
	}
	ipl_restore(ipl);

	if (ret < 0) {
		print_usage();
		return ret;
	}

	timespecsub(&ts_after, &ts_before, &ts_res);

	printf("\ntime: sec = %ld nsec = %ld\n", ts_res.tv_sec, ts_res.tv_nsec);

	return 0;
}
