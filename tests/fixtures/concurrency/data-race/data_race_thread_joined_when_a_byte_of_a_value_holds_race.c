// SPDX-License-Identifier: Apache-2.0
// main starts the writer when the whole value, 256, is above one, and joins it when one byte of it,
// 0, is: it is not, so the writer runs beside main's write and is never joined.
// Expected: one data race and one missing join.
#include <pthread.h>
#include <stddef.h>

static int shared;

static void* writer(void* argument)
{
    (void)argument;
    shared += 1;
    return NULL;
}

int main(int argc, char** argv)
{
    (void)argv;
    pthread_t thread;
    union
    {
        int whole;
        unsigned char byte;
    } n = {.whole = argc + 255};
    if (n.whole > 1)
        pthread_create(&thread, NULL, writer, NULL);
    if (n.byte > 1)
        pthread_join(thread, NULL);
    shared += 1;
    return shared;
}
