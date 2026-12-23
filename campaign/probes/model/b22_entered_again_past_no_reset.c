// SPDX-License-Identifier: Apache-2.0
// run keeps its static task's address in the task's self field and, once an earlier run left it
// there, points the field it read before at the other task. It starts the writer, handed the other
// task, into the handle the field leads to, joins through the field, then reads shared. The writer
// copies the spare identifier into the other task's handle: in a run where the field leads there,
// the join may wait for idle instead and the writer may still run (#241, #267).
// The inner cycle is entered at its test, once and past a store of its counter, or at the call,
// four times and past none. run runs four times.
// Expected: three data races: run's read of shared, and the two writers' writes of the other task's
// handle and of shared. One missing join, idle's, which no join names.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    pthread_t thread;
    pthread_t spare;
    struct Task* self;
};

static int shared;
static struct Task task;
static struct Task other;

static void* idle(void* argument)
{
    (void)argument;
    return NULL;
}

static void* writer(void* argument)
{
    struct Task* held = argument;
    held->thread = held->spare;
    shared += 1;
    return NULL;
}

static int run(void)
{
    struct Task* previous = task.self;
    task.self = &task;
    if (previous != NULL)
        previous->self = &other;
    pthread_create(&task.self->thread, NULL, writer, &other);
    pthread_join(task.self->thread, NULL);
    return shared;
}

int main(void)
{
    pthread_create(&other.spare, NULL, idle, NULL);
    int seen = 0;
    int count = 0;
    int resets = 0;
    int rounds = 0;
again:
    if (rounds++ < 4)
        goto body;
    if (++resets > 1)
        return seen;
    count = 5;
    goto test;
body:
    seen += run();
    ++count;
test:
    if (count < 1)
        goto body;
    goto again;
}
