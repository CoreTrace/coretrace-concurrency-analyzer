#include <pthread.h>
#include <stdatomic.h>
#include <stddef.h>
struct Task { pthread_t thread; pthread_t spare; struct Task* self; };
static int shared;
static pthread_mutex_t handles = PTHREAD_MUTEX_INITIALIZER;
static atomic_int swapped;
static void* idle(void* argument) { (void)argument; return NULL; }
static void* rewriting(void* argument)
{
    struct Task* task = argument;
    pthread_mutex_lock(&handles);
    task->thread = task->spare;
    task->spare = pthread_self();
    pthread_mutex_unlock(&handles);
    atomic_store_explicit(&swapped, 1, memory_order_release);
    shared += 1;
    return NULL;
}
int main(void)
{
    struct Task task = {0};
    task.self = &task;
    pthread_create(&task.spare, NULL, idle, NULL);
    pthread_mutex_lock(&handles);
    pthread_create(&task.thread, NULL, rewriting, &task);
    pthread_mutex_unlock(&handles);
    while (!atomic_load_explicit(&swapped, memory_order_acquire)) { }
    pthread_mutex_lock(&handles);
    pthread_t held = task.thread;
    pthread_mutex_unlock(&handles);
    pthread_join(held, NULL);
    int seen = shared;
    pthread_mutex_lock(&handles);
    held = task.spare;
    pthread_mutex_unlock(&handles);
    pthread_join(held, NULL);
    return seen;
}
