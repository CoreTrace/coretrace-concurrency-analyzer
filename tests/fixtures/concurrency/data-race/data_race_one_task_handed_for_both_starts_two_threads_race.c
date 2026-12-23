// SPDX-License-Identifier: Apache-2.0
// serve starts a writer into the handle of each of its tasks, and main hands it one task for both:
// the second start loses the identifier of the first writer. main joins the second one, then reads
// shared while the first may still run (#241, #267).
// Expected: two data races, the two writers' increments and main's read of shared against the first
// writer's. One missing join, the first writer's.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int rounds;
    pthread_t thread;
};

static int shared;

static void* writer(void* argument)
{
    (void)argument;
    shared += 1;
    return NULL;
}

static void serve(struct Task* first, struct Task* second)
{
    pthread_create(&first->thread, NULL, writer, NULL);
    pthread_create(&second->thread, NULL, writer, NULL);
}

int main(void)
{
    struct Task task = {0};
    serve(&task, &task);
    pthread_join(task.thread, NULL);
    return shared;
}
