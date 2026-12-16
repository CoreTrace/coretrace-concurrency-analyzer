// SPDX-License-Identifier: Apache-2.0
// The handle lies in a global another unit may name, and the thread calls a function another unit
// defines, which may write that global without being handed it: the join may wait for another
// thread. Expected: main's read of shared races with the thread's write of it.
#include <pthread.h>
#include <stddef.h>
struct Task
{
    int value;
    pthread_t thread;
};
struct Task task;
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
