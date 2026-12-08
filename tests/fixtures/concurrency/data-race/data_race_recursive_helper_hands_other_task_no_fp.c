// SPDX-License-Identifier: Apache-2.0
// A recursive helper starts the thread on one task's handle, handing it the other task, joins it,
// then starts the second; main hands two distinct tasks, so neither thread writes its own handle
// (#241). Expected: nothing.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int value;
    pthread_t thread;
};

static struct Task task;
static struct Task spare;
static int shared;

static void* writer(void* argument)
{
    struct Task* other = argument;
    other->value = 1;
    shared += 1;
    return NULL;
}

static void start(struct Task* first, struct Task* second, int depth)
{
    if (depth > 0)
    {
        start(first, second, depth - 1);
        return;
    }
    pthread_create(&first->thread, NULL, writer, second);
    pthread_join(first->thread, NULL);
    pthread_create(&second->thread, NULL, writer, first);
    pthread_join(second->thread, NULL);
}

int main(void)
{
    start(&task, &spare, 2);
    return shared;
}
