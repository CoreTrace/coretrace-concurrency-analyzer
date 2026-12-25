// SPDX-License-Identifier: Apache-2.0
// main starts two writers into one handle in a loop and joins it once: the first
// writer may still run. 2 race(s) expected (main's read, the writers' two overlapping writes).
#include <pthread.h>
#include <stddef.h>

static int shared;

static void* writer(void* argument)
{
    (void)argument;
    shared += 1;
    return NULL;
}

int main(void)
{
    pthread_t handle;
    for (int round = 0; round < 2; ++round)
        pthread_create(&handle, NULL, writer, NULL);
    pthread_join(handle, NULL);
    return shared;
}
