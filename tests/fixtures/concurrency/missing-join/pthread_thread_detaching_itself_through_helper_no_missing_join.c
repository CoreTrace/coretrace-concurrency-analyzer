// SPDX-License-Identifier: Apache-2.0
// The thread detaches itself through a helper it calls: its handle needs no join.
#include <pthread.h>
#include <stddef.h>

static void detach_self(void)
{
    pthread_detach(pthread_self());
}

static void* worker(void* argument)
{
    detach_self();
    return argument;
}

int main(void)
{
    pthread_t handle;
    pthread_create(&handle, NULL, worker, NULL);
    return 0;
}
