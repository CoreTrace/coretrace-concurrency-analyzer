// SPDX-License-Identifier: Apache-2.0
// launcher, a thread main joins first, starts the writer in the task. The writer calls report,
// which another unit defines: report may run no function of this unit, as launcher only goes to its
// creation, and cannot reach the handle. main's join ends the writer before main reads shared
// (#241, #267).
// Expected: no data race and no missing join.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int count;
    pthread_t thread;
};

void report(void);
static struct Task task;
static int shared;

static void* writer(void* argument)
{
    (void)argument;
    report();
    shared += 1;
    return NULL;
}

static void* launcher(void* argument)
{
    (void)argument;
    pthread_create(&task.thread, NULL, writer, NULL);
    return NULL;
}

int main(void)
{
    pthread_t first;
    pthread_create(&first, NULL, launcher, NULL);
    pthread_join(first, NULL);
    pthread_join(task.thread, NULL);
    return shared;
}
