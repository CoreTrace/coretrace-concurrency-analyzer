// SPDX-License-Identifier: Apache-2.0
// start creates writers into a global handle in a loop; main joins the handle once:
// the first writer may still run. 2 race(s) expected.
#include <pthread.h>
#include <stddef.h>

static int shared;
static pthread_t handle;

static void* writer(void* argument)
{
    (void)argument;
    shared += 1;
    return NULL;
}

static void start(int count)
{
    for (int round = 0; round <= count; ++round)
        pthread_create(&handle, NULL, writer, NULL);
}

int main(void)
{
    start(1);
    pthread_join(handle, NULL);
    return shared;
}
