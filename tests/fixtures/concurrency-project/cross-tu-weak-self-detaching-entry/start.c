// SPDX-License-Identifier: Apache-2.0
// Starts the worker on the weak body here, which detaches itself; the program links another
// unit's strong body, which does not, and nobody joins the thread.
#include <pthread.h>
#include <stddef.h>

__attribute__((weak)) void* worker(void* argument)
{
    pthread_detach(pthread_self());
    return argument;
}

void start_worker(void)
{
    pthread_t handle;
    pthread_create(&handle, NULL, worker, NULL);
}
