// SPDX-License-Identifier: Apache-2.0
// The thread ends through pthread_exit before it detaches itself when handed nothing: it ends
// joinable and nobody joins it.
#include <pthread.h>
#include <stddef.h>

static void* worker(void* argument)
{
    if (argument == NULL)
        pthread_exit(NULL);
    pthread_detach(pthread_self());
    return argument;
}

int main(void)
{
    pthread_t handle;
    pthread_create(&handle, NULL, worker, NULL);
    return 0;
}
