// SPDX-License-Identifier: Apache-2.0
// The handle lies in a global only this unit names, whose address goes nowhere, and the thread
// calls a function another unit defines, which cannot reach it: the join ends the thread. Expected:
// nothing.
#include <pthread.h>
#include <stddef.h>
struct Task
{
    int value;
    pthread_t thread;
};
static struct Task task;
static int shared;
void notify(void);
static void* writer(void* argument)
{
    (void)argument;
    notify();
    shared += 1;
    return NULL;
}
int main(void)
{
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_join(task.thread, NULL);
    return shared;
}
