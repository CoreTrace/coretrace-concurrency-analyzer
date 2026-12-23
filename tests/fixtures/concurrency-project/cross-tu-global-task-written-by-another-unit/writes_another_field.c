// SPDX-License-Identifier: Apache-2.0
// step writes a field of main's task beside the handle (#241, #267).
#include <pthread.h>

struct Task
{
    int count;
    pthread_t thread;
    int rounds;
};

extern struct Task task;

void step(void)
{
    task.rounds += 1;
}
