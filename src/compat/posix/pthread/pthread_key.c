/**
 * @file
 *
 * @date Oct 3, 2013
 * @author: Anton Bondarev
 */

#include <pthread.h>
#include <kernel/thread.h>
#include <kernel/thread/thread_local.h>
#include <kernel/task/thread_key_table.h>
#include <kernel/task/resource/thread_key_table.h>

int pthread_setspecific(pthread_key_t key, const void *value) {
	pthread_t pt = pthread_self();

	return thread_local_set(pt, key, (void *)value);
}

void *pthread_getspecific(pthread_key_t key) {
	pthread_t pt = pthread_self();

	return thread_local_get(pt, key);
}

int pthread_key_create(pthread_key_t *key, void (*destructor)(void *)) {
	pthread_t pt = pthread_self();

	struct thread_key_table *table = task_resource_thread_key_table(pt->task);
	int result = task_thread_key_create(pt->task, key);
	if (!result) {
		mutex_lock(&table->mutex);
		table->destructors[*key] = destructor;
		mutex_unlock(&table->mutex);
	}
	return result;
}

int pthread_key_delete(pthread_key_t key) {
	pthread_t pt = pthread_self();

	return task_thread_key_destroy(pt->task, key);
}

void pthread_tsd_cleanup(void) {
	pthread_t thread = pthread_self();
	struct thread_key_table *table = task_resource_thread_key_table(thread->task);
	unsigned round;
	size_t key;
	for (round = 0; round < 4; ++round) {
		int called = 0;
		for (key = 0; key < thread->local.size; ++key) {
			void (*destructor)(void *) = NULL;
			void *value;
			mutex_lock(&table->mutex);
			value = thread->local.storage[key];
			if (value && task_thread_key_exist(thread->task, key)) {
				destructor = table->destructors[key];
				thread->local.storage[key] = NULL;
			}
			mutex_unlock(&table->mutex);
			if (destructor) { called = 1; destructor(value); }
		}
		if (!called) { break; }
	}
}
