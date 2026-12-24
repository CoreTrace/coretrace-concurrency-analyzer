// SPDX-License-Identifier: Apache-2.0
// The writer is handed its task and counts in one of two fields of it, whichever a condition picks:
// neither is its handle. main's join ends the writer before main reads shared (#241, #267).
// Expected: no data race and no missing join.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int count;
    int seen;
    pthread_t thread;
};

static struct Task task;
static int shared;

static void* writer(void* argument)
{
    struct Task* mine = argument;
    int* one = mine->count > 0 ? &mine->count : &mine->seen;
    *one += 1;
    shared += 1;
    return NULL;
}

int main(void)
{
    pthread_create(&task.thread, NULL, writer, &task);
    pthread_join(task.thread, NULL);
    return shared;
}
