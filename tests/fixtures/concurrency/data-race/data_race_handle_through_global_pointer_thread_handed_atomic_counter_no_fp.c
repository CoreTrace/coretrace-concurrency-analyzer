// SPDX-License-Identifier: Apache-2.0
// The handle lies past a pointer read from a global, and the thread is handed an atomic counter it
// updates: an atomic update through an address keeps no copy of it, so no pointer read back may be
// the counter, and the join ends the thread (#241). Expected: nothing.
#include <pthread.h>
#include <stdatomic.h>
#include <stddef.h>

struct Task
{
    int value;
    pthread_t thread;
};

static struct Task task;
static struct Task* current = &task;
static atomic_int counted;
static int shared;

static void* writer(void* argument)
{
    atomic_fetch_add((atomic_int*)argument, 1);
    shared += 1;
    return NULL;
}

int main(void)
{
    pthread_create(&current->thread, NULL, writer, &counted);
    pthread_join(current->thread, NULL);
    return shared;
}
