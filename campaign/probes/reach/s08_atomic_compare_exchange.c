// Truth: 1/0: report may reach the task and replace its handle.
#include <pthread.h>
#include <stdatomic.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>

struct Task
{
    pthread_t thread;
    _Atomic(struct Task*) self;
};

void report(void);
void report_of(struct Task* seen);
static struct Task task;
static int shared;

static void* writer(void* argument)
{
    (void)argument;
    report();
    shared += 1;
    return NULL;
}

int main(void)
{
    atomic_store(&task.self, &task);
    struct Task* seen = NULL;
    if (!atomic_compare_exchange_strong(&task.self, &seen, NULL))
        report_of(seen);
    pthread_create(&task.thread, NULL, writer, &task);
    pthread_join(task.thread, NULL);
    return shared;
}
