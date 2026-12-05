// SPDX-License-Identifier: Apache-2.0
// As when the thread copies the address it stored in its own object out with memcpy, but a failed
// atomic compare-exchange takes those bytes out.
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
    union
    {
        struct Task* pointer;
        uintptr_t bits;
    } self;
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
    task->self.pointer = task;
    uintptr_t expected = 0;
    __atomic_compare_exchange_n(&task->self.bits, &expected, 0, 0, __ATOMIC_SEQ_CST,
                                __ATOMIC_SEQ_CST);
    published = expected;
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
