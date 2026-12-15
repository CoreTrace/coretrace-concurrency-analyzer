// SPDX-License-Identifier: Apache-2.0
// The thread detaches itself: its handle needs no join.
#include <pthread.h>
#include <stddef.h>

static void* worker(void* argument)
{
    pthread_detach(pthread_self());
    return argument;
}

int main(void)
{
    pthread_t handle;
    pthread_create(&handle, NULL, worker, NULL);
    return 0;
}
