// SPDX-License-Identifier: Apache-2.0
// run keeps its static task's address in the task's self field and, once an earlier run left it
// there, points the field it read before at the other task. It starts the writer, handed the other
// task, into the handle the field leads to, joins through the field, then reads shared. The writer
// copies the spare identifier into the other task's handle: in a run where the field leads there,
// the join may wait for idle instead and the writer may still run (#241, #267).
// A flag each round stores from the counter leaves the inner loop past its second run, before the
// counter rises, and the second outer round runs once more: run runs three times. The second run's
// writer may outlive it and run beside the third's.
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
    int inner = 0;
    for (int outer = 0; outer < 2; ++outer)
        for (; inner < 2; ++inner)
        {
            seen += run();
            int stop = inner >= 1;
            if (stop)
                break;
        }
    return seen;
}
