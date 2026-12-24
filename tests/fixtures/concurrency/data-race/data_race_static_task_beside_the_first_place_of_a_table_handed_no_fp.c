// SPDX-License-Identifier: Apache-2.0
// A table holds the addresses of two tasks from its initial value on. main hands report, which
// another unit defines and the writer calls, the other task, in the first place: report cannot
// reach the handle, and main's join ends the writer before main reads shared (#241, #267).
// Expected: no data race and no missing join.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int count;
    pthread_t thread;
};

void report(struct Task* seen);
static int shared;
static struct Task other;
static struct Task task;
static struct Task* tasks[2] = {&other, &task};

static void* writer(void* argument)
{
    (void)argument;
    report(NULL);
    shared += 1;
    return NULL;
}

int main(void)
{
    report(tasks[0]);
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_join(task.thread, NULL);
    return shared;
}
