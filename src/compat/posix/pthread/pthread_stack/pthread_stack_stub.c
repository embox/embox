/**
 * @file
 *
 * @date Jul 18, 2022
 * @author Anton Bondarev
 */

#include <errno.h>
#include <pthread.h>
#include <kernel/thread/types.h>

int pthread_attr_setstackaddr(pthread_attr_t *attr, void *stackaddr) {
	return ENOTSUP;
}

int pthread_attr_setstacksize(pthread_attr_t *attr, size_t stacksize) {
	if (!attr || stacksize < PTHREAD_STACK_MIN || stacksize > THREAD_DEFAULT_STACK_SIZE) {
		return EINVAL;
	}
	attr->stack_size = stacksize;
	return 0;
}

int pthread_attr_setstack(pthread_attr_t *attr, void *stackaddr, size_t stacksize) {
	return ENOTSUP;
}

int pthread_attr_getstackaddr(const pthread_attr_t *attr, void **stackaddr) {
	*stackaddr = attr->stack;

	return 0;
}

int pthread_attr_getstacksize(const pthread_attr_t *attr, size_t *stacksize) {
	*stacksize = attr->stack_size;
	return 0;
}

int pthread_attr_getstack(pthread_attr_t *attr,
                          void **stackaddr, size_t *stacksize) {
	*stackaddr = attr->stack;
	*stacksize = attr->stack_size;

	return 0;
}
