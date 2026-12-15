// SPDX-License-Identifier: Apache-2.0
// The handle lies in a global another unit may name, and the thread sorts two values with qsort,
// handing it a comparator another unit defines: qsort runs it on the thread, and it may write that
// global without being handed it, so the join may wait for another thread (#241).
// Expected: main's read of shared races with the thread's write of it.
#include <pthread.h>
#include <stddef.h>
#include <stdlib.h>

struct Task
{
    int value;
    pthread_t thread;
};

struct Task task;
static int shared;

int order(const void* left, const void* right);

static void* sorting(void* argument)
{
    (void)argument;
    int values[2] = {2, 1};
    qsort(values, 2, sizeof values[0], order);
    shared += 1;
    return NULL;
}

int main(void)
{
    pthread_create(&task.thread, NULL, sorting, NULL);
    pthread_join(task.thread, NULL);
    return shared;
}
