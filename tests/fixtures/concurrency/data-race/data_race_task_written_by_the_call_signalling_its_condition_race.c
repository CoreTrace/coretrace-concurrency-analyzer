// SPDX-License-Identifier: Apache-2.0
// wake writes the count of the task it is handed without its lock, then signals its condition,
// while the writer counts under the lock (#267).
// Expected: one data race, wake's write of the count against the writer's, and no missing join.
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

static void wake(struct Task* one)
{
    one->count = 0;
    pthread_cond_signal(&one->changed);
}

int main(void)
{
    pthread_t thread;
    pthread_create(&thread, NULL, writer, &task);
    wake(&task);
    pthread_join(thread, NULL);
    return 0;
}
