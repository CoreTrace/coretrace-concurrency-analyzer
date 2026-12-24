// SPDX-License-Identifier: Apache-2.0
// The second function of the table puts another identifier in the handle of main's task: main's
// join may not wait for the writer (#241, #267).
#include <pthread.h>

struct Task
{
    int count;
    pthread_t thread;
    int rounds;
};

extern struct Task task;
extern pthread_t another;

void first(void)
{
    task.count += 1;
}

void second(void)
{
    task.thread = another;
}
