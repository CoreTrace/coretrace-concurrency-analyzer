// SPDX-License-Identifier: Apache-2.0
// Starts a thread into the shared handle that detaches itself: that thread needs no join, but
// the handle is not resolved for whatever else another unit starts into it.
#include <pthread.h>
#include <stddef.h>

pthread_t g_worker;

static void* run(void* argument)
{
    pthread_detach(pthread_self());
    return argument;
}

void start_detached(void)
{
    pthread_create(&g_worker, NULL, run, NULL);
}
