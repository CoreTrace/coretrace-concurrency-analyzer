// SPDX-License-Identifier: Apache-2.0
// The thread runs for ever and detaches itself only when handed something: started with
// nothing, it never does, and nobody joins it.
#include <pthread.h>
#include <stddef.h>

static void* worker(void* argument)
{
    for (;;)
    {
        if (argument != NULL)
            pthread_detach(pthread_self());
    }
    return argument;
}

int main(void)
{
    pthread_t handle;
    pthread_create(&handle, NULL, worker, NULL);
    return 0;
}
