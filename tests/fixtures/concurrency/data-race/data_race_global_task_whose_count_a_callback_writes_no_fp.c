// SPDX-License-Identifier: Apache-2.0
// on_change, which another unit defines, keeps change, which this one hands it, and run_changes,
// which the writer calls, may run it. change writes another field than the writer's handle: main's
// join ends the writer before main reads shared (#241, #267).
// Expected: no data race and no missing join.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int count;
    pthread_t thread;
};

void on_change(void (*run)(void));
void run_changes(void);
static struct Task task;
static pthread_mutex_t guard = PTHREAD_MUTEX_INITIALIZER;
static int shared;

static void change(void)
{
    pthread_mutex_lock(&guard);
    task.count += 1;
    pthread_mutex_unlock(&guard);
}

static void* writer(void* argument)
{
    (void)argument;
    run_changes();
    shared += 1;
    return NULL;
}

int main(void)
{
    on_change(change);
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_join(task.thread, NULL);
    return shared;
}
