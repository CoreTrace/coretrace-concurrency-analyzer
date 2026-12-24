// SPDX-License-Identifier: Apache-2.0
// The writer hands fields of the task to functions, by the task's name: snprintf and clock_gettime
// fill the field they are handed and bump adds to its own. None writes the handle, and main's join
// ends the writer before main reads shared (#241, #267).
// Expected: no data race and no missing join.
#include <pthread.h>
#include <stddef.h>
#include <stdio.h>
#include <time.h>

struct Task
{
    int count;
    struct timespec since;
    char text[16];
    pthread_t thread;
};

static int shared;
static struct Task task;

static void bump(struct Task* one)
{
    one->count += 1;
}

static void* writer(void* argument)
{
    (void)argument;
    snprintf(&task.text[8], sizeof task.text - 8, "%d", 3);
    clock_gettime(CLOCK_MONOTONIC, &task.since);
    bump(&task);
    shared += 1;
    return NULL;
}

int main(void)
{
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_join(task.thread, NULL);
    return shared;
}
