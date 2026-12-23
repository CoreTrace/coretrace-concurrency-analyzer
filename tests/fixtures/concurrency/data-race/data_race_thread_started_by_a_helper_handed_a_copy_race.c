// SPDX-License-Identifier: Apache-2.0
// start starts the writer unless what it is handed lies where kept does. main hands it kept by
// value: the copy lies elsewhere, though the call may pass the address of kept for it, so the
// writer starts, and main reads shared before joining it (#267).
// Expected: main's read of shared races with the writer, and nothing else.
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

static void start(struct Big given)
{
    const struct Big* where = &given;
    if (where == &kept)
        return;
    pthread_create(&thread, NULL, writer, NULL);
}

int main(void)
{
    start(kept);
    const int seen = shared;
    if (thread)
        pthread_join(thread, NULL);
    return seen;
}
