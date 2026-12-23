// SPDX-License-Identifier: Apache-2.0
// start receives a copy of kept: where never leads to kept, so the cycle goes on and starts three
// writers into the handle; main joins the last alone.
#include <pthread.h>
#include <stddef.h>

struct Big
{
    long cells[8];
};

static int shared;
static pthread_t handle;
static struct Big kept;

static void* writer(void* argument)
{
    (void)argument;
    shared += 1;
    return NULL;
}

static void start(const struct Big* given)
{
    const struct Big* where = given;
    int round = 0;
create:
    pthread_create(&handle, NULL, writer, NULL);
    if (where == &kept)
        return;
    if (++round < 3)
        goto create;
}

int main(void)
{
    start(&kept);
    pthread_join(handle, NULL);
    return shared;
}
