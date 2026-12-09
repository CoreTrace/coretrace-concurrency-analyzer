// SPDX-License-Identifier: Apache-2.0
// Starts another thread into the same handle and never joins or detaches it.
#include <pthread.h>
#include <stddef.h>

extern pthread_t g_worker;

static void* idle(void* argument)
{
    return argument;
}

void start_other(void)
{
    pthread_create(&g_worker, NULL, idle, NULL);
}
