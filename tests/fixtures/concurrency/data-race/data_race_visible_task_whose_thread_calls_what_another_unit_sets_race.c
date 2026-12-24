// SPDX-License-Identifier: Apache-2.0
// Other units may name the task, and set the function the writer calls, as main does: that function
// may be of theirs, and replace the handle of the writer. main's join may then not wait for the
// writer (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment, and no missing
// join.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int count;
    pthread_t thread;
};

struct Task task;
static pthread_t spare;
static int shared;

static void count(void)
{
    task.count += 1;
}

static void (*step)(void) = count;

void set(void (*next)(void))
{
    step = next;
}

static void* idle(void* argument)
{
    return argument;
}

static void* writer(void* argument)
{
    step();
    shared += 1;
    return argument;
}

int main(void)
{
    set(count);
    pthread_create(&spare, NULL, idle, NULL);
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_join(task.thread, NULL);
    pthread_join(spare, NULL);
    return shared;
}
