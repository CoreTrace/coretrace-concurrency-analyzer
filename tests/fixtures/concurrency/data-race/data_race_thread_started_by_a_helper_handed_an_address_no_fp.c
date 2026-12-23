// SPDX-License-Identifier: Apache-2.0
// start starts the writer unless what it is handed lies where kept does. main hands it the address
// of kept: start starts nothing, and nothing runs beside main (#267).
// Expected: nothing.
#include <pthread.h>
#include <stddef.h>

struct Big
{
    long cells[8];
};

static struct Big kept;
static pthread_t thread;
static int shared;

static void* writer(void* argument)
{
    (void)argument;
    shared += 1;
    return NULL;
}

static void start(const struct Big* given)
{
    const struct Big* where = given;
    if (where == &kept)
        return;
    pthread_create(&thread, NULL, writer, NULL);
}

int main(void)
{
    start(&kept);
    const int seen = shared;
    if (thread)
        pthread_join(thread, NULL);
    return seen;
}
