// SPDX-License-Identifier: Apache-2.0
// main starts the writer when n, 256, is above one, and joins it when n narrowed to a byte is: it
// is not, so the writer runs beside main's write and is never joined.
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
    int n = argc + 255;
    if (n > 1)
        pthread_create(&thread, NULL, writer, NULL);
    if ((unsigned char)n > 1)
        pthread_join(thread, NULL);
    shared += 1;
    return shared;
}
