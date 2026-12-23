// SPDX-License-Identifier: Apache-2.0
// main starts the writer and joins it under one condition of one byte: where the writer was
// started, it is joined before main writes.
// Expected: no data race and no missing join.
#include <pthread.h>
#include <stddef.h>

static pthread_t thread;
static int shared;

static void* writer(void* argument)
{
    (void)argument;
    shared += 1;
    return NULL;
}

static void start(void)
{
    pthread_create(&thread, NULL, writer, NULL);
}

static void stop(void)
{
    pthread_join(thread, NULL);
}

int main(int argc, char** argv)
{
    (void)argv;
    union
    {
        int whole;
        unsigned char byte;
    } n = {.whole = argc + 255};
    if (n.byte > 1)
        start();
    if (n.byte > 1)
        stop();
    shared += 1;
    return shared;
}
