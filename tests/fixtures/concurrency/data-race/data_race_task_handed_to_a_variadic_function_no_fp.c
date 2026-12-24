// SPDX-License-Identifier: Apache-2.0
// The writer hands its task to a function that takes any number of values after it, which counts in
// the task and prints the values: main's join ends the writer before main reads shared (#241,
// #267).
// Expected: no data race and no missing join.
#include <pthread.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>

struct Task
{
    int count;
    pthread_t thread;
};

static struct Task task;
static int shared;

static void note(struct Task* one, const char* format, ...)
{
    va_list values;
    va_start(values, format);
    vprintf(format, values);
    va_end(values);
    one->count += 1;
}

static void* writer(void* argument)
{
    (void)argument;
    note(&task, "%d\n", 1);
    shared += 1;
    return NULL;
}

int main(void)
{
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_join(task.thread, NULL);
    return shared;
}
