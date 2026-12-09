// SPDX-License-Identifier: Apache-2.0
// Starts a thread into the shared handle detached from the start: that thread needs no join, but
// the handle is not resolved for whatever else another unit starts into it.
#include <pthread.h>
#include <stddef.h>

pthread_t g_worker;

static void* run(void* argument)
{
    return argument;
}

void start_detached(void)
{
    pthread_attr_t attributes;
    pthread_attr_init(&attributes);
    pthread_attr_setdetachstate(&attributes, PTHREAD_CREATE_DETACHED);
    pthread_create(&g_worker, &attributes, run, NULL);
    pthread_attr_destroy(&attributes);
}
