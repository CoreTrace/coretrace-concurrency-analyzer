// SPDX-License-Identifier: Apache-2.0
// main copies a text into the task, and hands report the pointer strcpy returns, which leads into
// it. Another unit defines report, and the writer calls it: report may put another identifier in
// the handle, main's join may then wait for another thread, and the writer still run (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment, and no missing
// join.
#include <pthread.h>
#include <stddef.h>
#include <string.h>

struct Task
{
    int count;
    char text[16];
    pthread_t thread;
};

void report(char* seen);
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
    report(strcpy(task.text, "writer"));
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_join(task.thread, NULL);
    return shared;
}
