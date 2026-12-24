// SPDX-License-Identifier: Apache-2.0
// fill starts a writer into second, then one into first, which are one task here: the second start
// overwrites the identifier of the first writer. run joins the task once, two calls up, and
// returns: the first writer may still run when main reads shared. Other units see the task, and
// report, which the writers call, may write its handle (#241, #267).
// Expected: one data race, main's read of shared against the writers' increment, which a lock keeps
// apart from each other. One missing join: run joins one of the two threads.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int count;
    pthread_t thread;
};

void report(void);
struct Task task;
static pthread_mutex_t guard = PTHREAD_MUTEX_INITIALIZER;
static int shared;

static void* writer(void* argument)
{
    (void)argument;
    report();
    pthread_mutex_lock(&guard);
    shared += 1;
    pthread_mutex_unlock(&guard);
    return NULL;
}

static void fill(struct Task* first, struct Task* second)
{
    pthread_create(&second->thread, NULL, writer, NULL);
    pthread_create(&first->thread, NULL, writer, NULL);
}

static void begin(void)
{
    fill(&task, &task);
}

static void run(void)
{
    begin();
    pthread_join(task.thread, NULL);
}

int main(void)
{
    run();
    return shared;
}
