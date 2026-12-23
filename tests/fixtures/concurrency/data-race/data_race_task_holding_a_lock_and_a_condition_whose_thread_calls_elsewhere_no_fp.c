// SPDX-License-Identifier: Apache-2.0
// main initializes a lock and a condition the task holds, and the writer takes the lock: the
// runtime alone reads their addresses again. Report, which another unit defines, cannot reach the
// handle, and main's join ends the writer before main reads shared (#241, #267).
// Expected: no data race and no missing join.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int ready;
    pthread_t thread;
    pthread_mutex_t lock;
    pthread_cond_t changed;
};

void report(void);
static int shared;

static void* writer(void* argument)
{
    struct Task* held = argument;
    report();
    pthread_mutex_lock(&held->lock);
    held->ready = 1;
    pthread_mutex_unlock(&held->lock);
    shared += 1;
    return NULL;
}

int main(void)
{
    struct Task task = {0};
    pthread_mutex_init(&task.lock, NULL);
    pthread_cond_init(&task.changed, NULL);
    pthread_create(&task.thread, NULL, writer, &task);
    pthread_join(task.thread, NULL);
    return shared;
}
