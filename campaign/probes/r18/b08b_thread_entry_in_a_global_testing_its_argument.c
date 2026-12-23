// SPDX-License-Identifier: Apache-2.0
// worker, started into a global handle with a null argument, starts two writers into one handle when its argument is
// null, then joins the handle once: the first writer may still run.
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
    if (argument == NULL)
        for (int round = 0; round < 2; ++round)
            pthread_create(&handle, NULL, writer, NULL);
    pthread_join(handle, NULL);
    return (void*)(long)shared;
}

int main(void)
{

    pthread_create(&thread, NULL, worker, NULL);
    pthread_join(thread, NULL);
    return 0;
}
