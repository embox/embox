/**
 * @file
 * @brief syscall(2) for SYS_gettid, which libc++abi needs per thread
 */

#include <errno.h>
#include <sys/syscall.h>

#include <kernel/thread.h>

long syscall(long number, ...) {
	switch (number) {
	case SYS_gettid:
		/* Thread ids start at 1; 0 is "no owner" to libc++abi. */
		return thread_self()->id;
	default:
		errno = ENOSYS;
		return -1;
	}
}
