// SPDX-License-Identifier: Apache-2.0
// The handle lies in a global the thread writes directly, but only another field of it: the bytes
// it writes miss the handle, so main's join ends the thread (#241). Expected: nothing.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int value;
    pthread_t thread;
};

static struct Task task;
static int shared;

static void* writer(void* argument)
{
    (void)argument;
    task.value = 1;
    shared += 1;
    return NULL;
}

int main(void)
{
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_join(task.thread, NULL);
    return shared + task.value;
}
