// SPDX-License-Identifier: Apache-2.0
// run, which main calls three times after starting an idle thread into the other task's spare
// identifier, keeps its static task's address in the task's self field and, once an earlier call
// left it there, points the field it read before at the other task: the handle the field leads to
// changes from one run to the next. Each run starts the writer, handed the other task, into that
// handle, reads shared, and joins through the same field, which nothing writes between the creation
// and the join. The writer touches the other task's count and copies its spare identifier into its
// last one, never a handle; on macOS, where an identifier is a pointer, that puts back in the other
// task a pointer read out of it. After the join, run compares the two identifiers with
// pthread_equal, which only names threads: each join waits for its own writer, and no two writers
// run at once (#241).
// Expected: one data race, run's read of shared against the writer's increment.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    pthread_t thread;
    pthread_t spare;
    pthread_t last;
    struct Task* self;
    int count;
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
    held->count += 1;
    held->last = held->spare;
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
    int seen = shared;
    pthread_join(task.self->thread, NULL);
    return seen + pthread_equal(other.last, other.spare);
}

int main(void)
{
    pthread_create(&other.spare, NULL, idle, NULL);
    int seen = run();
    seen += run();
    seen += run();
    pthread_join(other.spare, NULL);
    return seen;
}
