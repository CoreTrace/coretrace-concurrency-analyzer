// SPDX-License-Identifier: Apache-2.0
// The writer hands the task, by its name, to exchange, which puts main's identifier in the handle
// and the writer's beside it: main's first join may name main itself and wait for no one while the
// writer still runs, and the second one waits for the writer (#241, #267).
// Expected: three data races, each of main's joins reading an identifier against the writer's write
// of it, and main's read of shared against the writer's increment, and no missing join.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int count;
    pthread_t thread;
    pthread_t other;
};

static int shared;
static struct Task task;

static void exchange(struct Task* one)
{
    one->thread = one->other;
    one->other = pthread_self();
}

static void* writer(void* argument)
{
    (void)argument;
    exchange(&task);
    shared += 1;
    return NULL;
}

int main(void)
{
    task.other = pthread_self();
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_join(task.thread, NULL);
    int seen = shared;
    pthread_join(task.other, NULL);
    return seen;
}
