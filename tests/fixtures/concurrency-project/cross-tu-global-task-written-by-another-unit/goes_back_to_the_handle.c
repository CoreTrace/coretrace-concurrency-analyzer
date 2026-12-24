// SPDX-License-Identifier: Apache-2.0
// step goes back from the field it is handed to the task holding it, and puts another identifier in
// the handle: main's join may not wait for the writer (#241, #267).
#include <pthread.h>
#include <stddef.h>

struct Task
{
    pthread_t other;
    int count;
    pthread_t thread;
};

void step(int* count)
{
    struct Task* task = (struct Task*)((char*)count - offsetof(struct Task, count));
    task->thread = task->other;
}
