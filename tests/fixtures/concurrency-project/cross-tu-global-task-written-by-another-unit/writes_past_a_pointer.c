// SPDX-License-Identifier: Apache-2.0
// step puts the identifier in spare in the handle of the task current leads to, which
// another unit sets (#241, #267).
#include <pthread.h>

struct Task
{
    int count;
    pthread_t thread;
    int rounds;
};

extern struct Task* current;
static pthread_t spare;

void step(void)
{
    current->thread = spare;
}
