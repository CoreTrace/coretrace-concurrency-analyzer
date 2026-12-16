// SPDX-License-Identifier: Apache-2.0
// Unit of main: it reads alpha while poke writes it, then runs worker to completion and calls its
// own copy of race_here. Each unit reports the race inside race_here: the program has it once.
#include "race.h"

int counter;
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
    int early = alpha;
    pthread_join(first, NULL);
    pthread_t thread;
    pthread_create(&thread, NULL, worker, NULL);
    pthread_join(thread, NULL);
    race_here();
    return early;
}
