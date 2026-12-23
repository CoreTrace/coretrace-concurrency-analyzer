// SPDX-License-Identifier: Apache-2.0
// The task keeps its own address, which main takes back with an atomic exchange and hands to
// report; another unit defines report, and the writer calls it: report may put another identifier
// in the handle, main's join may then wait for another thread, and the writer still run (#241,
// #267).
// Expected: one data race, main's read of shared against the writer's increment, and no missing
// join.
#include <pthread.h>
#include <stdatomic.h>
#include <stddef.h>

struct Task
{
    int count;
    pthread_t thread;
    _Atomic(struct Task*) self;
};

void report(struct Task* seen);
static int shared;
static struct Task task;

static void* writer(void* argument)
{
    (void)argument;
    report(NULL);
    shared += 1;
    return NULL;
}

int main(void)
{
    atomic_store(&task.self, &task);
    report(atomic_exchange(&task.self, NULL));
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_join(task.thread, NULL);
    return shared;
}
