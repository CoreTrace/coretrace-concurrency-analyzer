// SPDX-License-Identifier: Apache-2.0
// The function local to the unit, its address kept in a local never called through, handed two
// objects by main's direct call (#241).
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

static int work(struct Task* task, struct Task* other)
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
    int (*keep)(struct Task*, struct Task*) = work;
    (void)keep;
    int seen = work(&task, &other);
    pthread_join(task.spare, NULL);
    return seen;
}
