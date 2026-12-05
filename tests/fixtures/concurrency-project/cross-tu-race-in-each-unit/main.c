// SPDX-License-Identifier: Apache-2.0
// Unit of main: it reads alpha while poke writes it, then starts the other unit's worker twice.
// Each unit reports the race found in it, and numbers its diagnostics from one.
#include <pthread.h>
#include <stddef.h>

int alpha;

void* worker(void* argument);

static void* poke(void* argument)
{
    (void)argument;
    alpha += 1;
    return NULL;
}

int main(void)
{
    pthread_t first;
    pthread_create(&first, NULL, poke, NULL);
    int seen = alpha;
    pthread_join(first, NULL);
    pthread_t workers[2];
    for (int index = 0; index < 2; ++index)
        pthread_create(&workers[index], NULL, worker, NULL);
    for (int index = 0; index < 2; ++index)
        pthread_join(workers[index], NULL);
    return seen;
}
