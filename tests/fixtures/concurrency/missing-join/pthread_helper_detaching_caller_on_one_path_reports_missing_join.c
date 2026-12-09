// SPDX-License-Identifier: Apache-2.0
// The helper detaches the thread calling it only when told to, and the worker tells it not to:
// the worker stays joinable and nobody joins it.
#include <pthread.h>
#include <stddef.h>

static void detach_self_if(int asked)
{
    if (asked)
        pthread_detach(pthread_self());
}

static void* worker(void* argument)
{
    detach_self_if(argument != NULL);
    return argument;
}

int main(void)
{
    pthread_t handle;
    pthread_create(&handle, NULL, worker, NULL);
    return 0;
}
