// SPDX-License-Identifier: Apache-2.0
// clean destroys the lock of the task it is handed while the writer may still take it. Destroying a
// lock is no use of it that the runtime orders: the call stays an access of main's to the task,
// beside the writer's (#267).
// Expected: one data race, main's call against the writer's write of the task, and no missing join.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int count;
    pthread_mutex_t lock;
    pthread_cond_t changed;
};

static struct Task task = {0, PTHREAD_MUTEX_INITIALIZER, PTHREAD_COND_INITIALIZER};

static void* writer(void* argument)
{
    struct Task* held = argument;
    pthread_mutex_lock(&held->lock);
    held->count += 1;
    pthread_mutex_unlock(&held->lock);
    return NULL;
}

static void clean(struct Task* one)
{
    pthread_mutex_destroy(&one->lock);
}

int main(void)
{
    pthread_t thread;
    pthread_create(&thread, NULL, writer, &task);
    clean(&task);
    pthread_join(thread, NULL);
    return 0;
}
