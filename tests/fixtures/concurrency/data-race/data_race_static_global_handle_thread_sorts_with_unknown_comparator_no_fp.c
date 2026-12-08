// SPDX-License-Identifier: Apache-2.0
// The handle lies in a global only this unit names, whose address goes nowhere, and the thread
// sorts two values with qsort, handing it a comparator another unit defines: qsort runs it on the
// thread, but it cannot reach that global, and the join ends the thread (#241).
// Expected: nothing.
#include <pthread.h>
#include <stddef.h>
#include <stdlib.h>

struct Task
{
    int value;
    pthread_t thread;
};

static struct Task task;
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
