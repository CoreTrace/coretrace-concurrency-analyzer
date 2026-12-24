// SPDX-License-Identifier: Apache-2.0
// main puts the address of its handles in a table, which a function reads through a pointer to that
// table: what the function gives back is the first handle, where main puts the identifier of idle.
// The first writer may still run past the joins (#241, #267).
// Expected: one data race, main's read of shared against a writer's increment. Two missing joins:
// main joins idle in place of the first writer, whose loop then ends none for certain.
#include <pthread.h>
#include <stddef.h>

struct Table
{
    int number;
    pthread_t* handles;
    pthread_t* others;
};

static struct Table table;
static struct Table* where = &table;
static pthread_mutex_t guard = PTHREAD_MUTEX_INITIALIZER;
static int shared;

static pthread_t* current(void)
{
    return where->handles;
}

static void* idle(void* argument)
{
    return argument;
}

static void* writer(void* argument)
{
    pthread_mutex_lock(&guard);
    shared += 1;
    pthread_mutex_unlock(&guard);
    return argument;
}

int main(void)
{
    pthread_t spare;
    pthread_t handles[2];
    pthread_t others[2];
    table.handles = handles;
    table.others = others;
    pthread_create(&spare, NULL, idle, NULL);
    for (int i = 0; i < 2; ++i)
        pthread_create(&handles[i], NULL, writer, NULL);
    *current() = spare;
    for (int i = 0; i < 2; ++i)
        pthread_join(handles[i], NULL);
    return shared;
}
