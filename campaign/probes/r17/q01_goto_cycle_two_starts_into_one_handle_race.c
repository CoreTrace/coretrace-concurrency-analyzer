// SPDX-License-Identifier: Apache-2.0
// main starts two writers into one handle through a goto cycle and joins it once: the first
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
    int round = 0;
    if (shared == 0)
        goto start;
    goto test;
start:
    pthread_create(&handle, NULL, writer, NULL);
test:
    if (round++ < 1)
        goto start;
    pthread_join(handle, NULL);
    return shared;
}
