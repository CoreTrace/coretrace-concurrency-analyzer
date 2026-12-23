// SPDX-License-Identifier: Apache-2.0
// The writer clears the task from one of its fields to its end, the handle included: main's join
// may read it cleared and not wait for the writer (#241, #267).
// Expected: two data races, main's join reading the handle against the writer's write of it, and
// main's read of shared against the writer's increment, and no missing join.
#include <pthread.h>
#include <stddef.h>
#include <string.h>

struct Task
{
    int count;
    pthread_t thread;
};

static int shared;
static struct Task task;

static void* writer(void* argument)
{
    (void)argument;
    memset(&task.count, 0, sizeof task - offsetof(struct Task, count));
    shared += 1;
    return NULL;
}

int main(void)
{
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_join(task.thread, NULL);
    return shared;
}
