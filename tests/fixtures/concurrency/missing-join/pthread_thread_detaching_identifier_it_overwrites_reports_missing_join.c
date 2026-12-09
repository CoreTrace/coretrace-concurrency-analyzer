// SPDX-License-Identifier: Apache-2.0
// The worker keeps its own identifier in a local, then overwrites it with a handle no thread was
// started into before detaching it: it never detaches itself, and nobody joins it.
#include <pthread.h>
#include <stddef.h>

static pthread_t unset;

static void* worker(void* argument)
{
    pthread_t target = pthread_self();
    target = unset;
    pthread_detach(target);
    return argument;
}

int main(void)
{
    pthread_t handle;
    pthread_create(&handle, NULL, worker, NULL);
    return 0;
}
