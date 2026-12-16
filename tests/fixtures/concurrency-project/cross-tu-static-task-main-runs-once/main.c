// SPDX-License-Identifier: Apache-2.0
// main reads its static task's self field before keeping the task's own address there, and would
// point the field at the other task through that copy were it not null. The other unit's again()
// calls nothing back, so main runs once: the copy is null, idle is started into other.spare and
// never joined, and the writer, handed the other task, replaces other.thread, not its own handle.
// The join through the field waits for the writer before main reads shared (#241).
// Expected (project): idle's creation is reported as never joined, and nothing else.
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

void again(void);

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

int main(void)
{
    struct Task* previous = task.self;
    task.self = &task;
    if (previous != NULL)
        previous->self = &other;
    else
        pthread_create(&other.spare, NULL, idle, NULL);
    pthread_create(&task.self->thread, NULL, writer, &other);
    pthread_join(task.self->thread, NULL);
    int seen = shared;
    if (previous == NULL)
        again();
    return seen;
}
