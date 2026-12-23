// SPDX-License-Identifier: Apache-2.0
// worker, started into a global handle with a null argument, enters its goto cycle at the creation
// when its argument is null: it starts two writers into one handle, then joins the handle once.
// Truth: races on shared between the writers, and between worker's read and the first writer.
#include <pthread.h>
#include <stddef.h>

static int shared;
static pthread_t handle;
static pthread_t thread;

static void* writer(void* argument)
{
    (void)argument;
    shared += 1;
    return NULL;
}

static void* worker(void* argument)
{
    int round = 0;
    if (argument == NULL)
        goto create;
    goto test;
create:
    pthread_create(&handle, NULL, writer, NULL);
test:
    if (round++ < 1)
        goto create;
    pthread_join(handle, NULL);
    return (void*)(long)shared;
}

int main(void)
{
    pthread_create(&thread, NULL, worker, NULL);
    pthread_join(thread, NULL);
    return 0;
}
