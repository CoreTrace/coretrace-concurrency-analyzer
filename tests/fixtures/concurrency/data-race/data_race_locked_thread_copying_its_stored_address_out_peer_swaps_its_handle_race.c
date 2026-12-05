// SPDX-License-Identifier: Apache-2.0
// A thread stores the pointer it is handed in its own object, copies those bytes out as a number,
// then waits while another thread rebuilds the address and swaps the thread's handle with the
// spare's through it. Main's first join then waits for the spare while the thread still runs; its
// second join, of the spare's slot, ends the thread. The handles are swapped and read under one
// lock, so they do not race.
// Expected: one data race, main's read of shared between its joins against rewriting.
#include <pthread.h>
#include <stdatomic.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

struct Task
{
    int value;
    pthread_t thread;
    struct Task* self;
};

static uintptr_t published;
static int shared;
static pthread_t spare;
static atomic_int ready;
static atomic_int changed;
static pthread_mutex_t handles = PTHREAD_MUTEX_INITIALIZER;

static void* idle(void* argument)
{
    (void)argument;
    return NULL;
}

static void* rewriting(void* argument)
{
    struct Task* task = argument;
    task->self = task;
    memcpy(&published, &task->self, sizeof published);
    atomic_store_explicit(&ready, 1, memory_order_release);
    while (!atomic_load_explicit(&changed, memory_order_acquire))
    {
    }
    shared += 1;
    return NULL;
}

static void* peer(void* argument)
{
    (void)argument;
    while (!atomic_load_explicit(&ready, memory_order_acquire))
    {
    }
    struct Task* again = (struct Task*)published;
    pthread_mutex_lock(&handles);
    pthread_t first = again->thread;
    again->thread = spare;
    spare = first;
    pthread_mutex_unlock(&handles);
    atomic_store_explicit(&changed, 1, memory_order_release);
    return NULL;
}

int main(void)
{
    struct Task task = {0};
    pthread_create(&spare, NULL, idle, NULL);
    pthread_create(&task.thread, NULL, rewriting, &task);
    pthread_t other;
    pthread_create(&other, NULL, peer, NULL);
    pthread_join(other, NULL);
    pthread_mutex_lock(&handles);
    pthread_t first = task.thread;
    pthread_mutex_unlock(&handles);
    pthread_join(first, NULL);
    int seen = shared;
    pthread_mutex_lock(&handles);
    pthread_t second = spare;
    pthread_mutex_unlock(&handles);
    pthread_join(second, NULL);
    return seen;
}
