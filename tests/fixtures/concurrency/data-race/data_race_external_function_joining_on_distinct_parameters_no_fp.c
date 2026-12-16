// SPDX-License-Identifier: Apache-2.0
// The function with external linkage starting and joining a thread, handed two objects by its
// only call in the unit. Another unit may call it too, in runs this analysis of the unit alone
// does not follow: nothing is concluded of them, and the call it sees is proven (#241).
// Expected: no race: its join waits for rewriting.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int value;
    pthread_t thread;
    pthread_t spare;
};

static int shared;

/* Gives the spare handle a thread to name. */
static void* idle(void* argument)
{
    (void)argument;
    return NULL;
}

/* Installs the spare's handle in place of its own, then writes shared. */
static void* rewriting(void* argument)
{
    struct Task* task = argument;
    task->thread = task->spare;
    shared += 1;
    return NULL;
}

int work(struct Task* task, struct Task* other)
{
    pthread_create(&task->thread, NULL, rewriting, other);
    pthread_join(task->thread, NULL);
    return shared;
}

int main(void)
{
    struct Task task = {0};
    struct Task other = {0};
    pthread_create(&task.spare, NULL, idle, NULL);
    int seen = work(&task, &other);
    pthread_join(task.spare, NULL);
    return seen;
}
