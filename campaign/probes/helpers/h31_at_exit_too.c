// SPDX-License-Identifier: Apache-2.0
// h31_at_exit_too. Expected: three data races, and one missing join, idle's.
#include <stdlib.h>
#include <pthread.h>
#include <stddef.h>

struct Task
{
    pthread_t thread;
    pthread_t spare;
    struct Task* self;
};

static int shared;
static struct Task task;
static struct Task other;

static void* idle(void* argument)
{
    (void)argument;
    return NULL;
}

static void* writer(void* argument)
{
    struct Task* held = argument;
    held->thread = held->spare;
    shared += 1;
    return NULL;
}

static int run(void)
{
    struct Task* previous = task.self;
    task.self = &task;
    if (previous != NULL)
        previous->self = &other;
    pthread_create(&task.self->thread, NULL, writer, &other);
    pthread_join(task.self->thread, NULL);
    return shared;
}

static int more(void);
static int serve(void)
{
    return run();
}
static void at_end(void)
{
    more();
}
static int more(void)
{
    return serve();
}

int main(int argc, char** argv)
{
    (void)argv;
    (void)argc;
    pthread_create(&other.spare, NULL, idle, NULL);
    int seen = 0;
    atexit(at_end); seen = serve(); at_end(); at_end();
    return seen;
}
