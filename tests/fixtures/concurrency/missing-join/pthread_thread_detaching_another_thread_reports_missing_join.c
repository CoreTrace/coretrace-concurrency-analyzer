// SPDX-License-Identifier: Apache-2.0
// The worker detaches the helper main started, not itself: nobody joins or detaches the worker.
#include <pthread.h>
#include <stddef.h>

static pthread_t helper;

static void* idle(void* argument)
{
    return argument;
}

static void* worker(void* argument)
{
    pthread_detach(helper);
    return argument;
}

int main(void)
{
    pthread_t handle;
    pthread_create(&helper, NULL, idle, NULL);
    pthread_create(&handle, NULL, worker, NULL);
    return 0;
}
