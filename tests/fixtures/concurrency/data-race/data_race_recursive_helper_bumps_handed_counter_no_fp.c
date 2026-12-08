// SPDX-License-Identifier: Apache-2.0
// The handle lies past a pointer read from a global; the thread is handed a counter it bumps
// through a recursive helper, which keeps no copy of its address: no pointer read back may be the
// counter, and the join ends the thread (#241). Expected: nothing.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int value;
    pthread_t thread;
};

static struct Task task;
static struct Task* current = &task;
static int counted;
static int shared;

static void bump(int* counter, int depth)
{
    if (depth > 0)
    {
        bump(counter, depth - 1);
        return;
    }
    *counter += 1;
}

static void* writer(void* argument)
{
    bump(argument, 2);
    shared += 1;
    return NULL;
}

int main(void)
{
    pthread_create(&current->thread, NULL, writer, &counted);
    pthread_join(current->thread, NULL);
    return shared + counted;
}
