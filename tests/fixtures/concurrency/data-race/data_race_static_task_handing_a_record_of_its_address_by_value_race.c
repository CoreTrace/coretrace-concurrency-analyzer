// SPDX-License-Identifier: Apache-2.0
// The task keeps its own address in a record, which main hands to report by value; another unit
// defines report, and the writer calls it: report may put another identifier in the handle, main's
// join may then wait for another thread, and the writer still run (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment, and no missing
// join.
#include <pthread.h>
#include <stddef.h>

struct Record
{
    void* at;
    long count;
};
struct Task
{
    int count;
    pthread_t thread;
    struct Record record;
};

void report(struct Record seen);
static int shared;
static struct Task task;

static void* writer(void* argument)
{
    (void)argument;
    struct Record none = {NULL, 0};
    report(none);
    shared += 1;
    return NULL;
}

int main(void)
{
    task.record.at = &task;
    report(task.record);
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_join(task.thread, NULL);
    return shared;
}
