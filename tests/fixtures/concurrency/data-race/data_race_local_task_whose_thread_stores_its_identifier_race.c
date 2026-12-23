// SPDX-License-Identifier: Apache-2.0
// The writer stores its own identifier in its handle, which holds it already: main's join waits for
// the writer before main reads shared (#210, #267).
// Expected: one data race, main's join reading the handle against the writer's write of it, and no
// missing join.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    pthread_t thread;
};

static int shared;

static void* writer(void* argument)
{
    struct Task* task = argument;
    task->thread = pthread_self();
    shared += 1;
    return NULL;
}

int main(void)
{
    struct Task task = {0};
    pthread_create(&task.thread, NULL, writer, &task);
    pthread_join(task.thread, NULL);
    return shared;
}
