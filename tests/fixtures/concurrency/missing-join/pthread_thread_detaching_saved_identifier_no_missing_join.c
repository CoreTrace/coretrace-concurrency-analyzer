// SPDX-License-Identifier: Apache-2.0
// The thread keeps its own identifier in a local and detaches it: its handle needs no join.
#include <pthread.h>
#include <stddef.h>

static void* worker(void* argument)
{
    pthread_t self = pthread_self();
    pthread_detach(self);
    return argument;
}

int main(void)
{
    pthread_t handle;
    pthread_create(&handle, NULL, worker, NULL);
    return 0;
}
