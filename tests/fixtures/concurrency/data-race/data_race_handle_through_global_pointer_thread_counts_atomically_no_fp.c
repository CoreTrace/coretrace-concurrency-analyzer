// SPDX-License-Identifier: Apache-2.0
// The handle lies past a pointer read from a global, and the thread counts in an atomic global
// whose address only atomic updates use: no pointer read back may be that counter, which holds no
// handle, so the join ends the thread (#241). Expected: nothing.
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
    (void)argument;
    atomic_fetch_add(&counted, 1);
    shared += 1;
    return NULL;
}

int main(void)
{
    pthread_create(&current->thread, NULL, writer, NULL);
    pthread_join(current->thread, NULL);
    return shared;
}
