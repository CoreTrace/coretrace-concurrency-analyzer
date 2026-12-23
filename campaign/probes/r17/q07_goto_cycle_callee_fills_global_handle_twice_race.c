// SPDX-License-Identifier: Apache-2.0
// start creates writers into a global handle through a goto cycle; main joins the handle once:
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
    int round = 0;
    if (count == 0)
        goto create;
    goto test;
create:
    pthread_create(&handle, NULL, writer, NULL);
test:
    if (round++ < count)
        goto create;
}

int main(void)
{
    start(1);
    pthread_join(handle, NULL);
    return shared;
}
