// SPDX-License-Identifier: Apache-2.0
// The functions of the table write other fields of main's task (#241, #267).
#include <pthread.h>

struct Task
{
    int count;
    pthread_t thread;
    int rounds;
};

extern struct Task task;

void first(void)
{
    task.count += 1;
}

void second(void)
{
    task.rounds += 1;
}
