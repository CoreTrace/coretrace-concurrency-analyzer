// SPDX-License-Identifier: Apache-2.0
// The handle lies in a local whose address main hands a function another unit defines, which may
// keep it, and the thread calls another such function, which may then write the handle. Expected:
// main's read of shared races with the thread's write of it.
#include <pthread.h>
#include <stddef.h>
struct Task
{
    int value;
    pthread_t thread;
};
static int shared;
void publish(struct Task* task);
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
    struct Task task = {0};
    publish(&task);
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_join(task.thread, NULL);
    return shared;
}
