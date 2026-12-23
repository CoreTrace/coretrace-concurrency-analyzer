// SPDX-License-Identifier: Apache-2.0
// run keeps its static task's address in the task's self field and, once an earlier run left it
// there, points the field it read before at the other task. It starts the writer, handed the other
// task, into the handle the field leads to, joins through the field, then reads shared. The writer
// copies the spare identifier into the other task's handle: in a run where the field leads there,
// the join may wait for idle instead and the writer may still run (#241, #267).
// serve calls run once, then again, which calls serve once more while turns are left: main calls
// serve once, and run runs three times.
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

static int again(int turns);

static int serve(int turns)
{
    int seen = run();
    if (turns > 1)
        seen += again(turns - 1);
    return seen;
}

static int again(int turns)
{
    return serve(turns);
}

int main(void)
{
    pthread_create(&other.spare, NULL, idle, NULL);
    return serve(3);
}
