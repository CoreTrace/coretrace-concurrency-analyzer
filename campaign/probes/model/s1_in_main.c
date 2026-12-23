#include <pthread.h>
#include <stddef.h>
struct Task { pthread_t thread; pthread_t spare; };
static int shared;
static pthread_mutex_t handles = PTHREAD_MUTEX_INITIALIZER;
static void* rewriting(void* argument)
{
    struct Task* task = argument;
    pthread_t me = pthread_self();
    (void)me;
    pthread_mutex_lock(&handles);
    task->thread = task->spare;
    pthread_mutex_unlock(&handles);
    shared += 1;
    return NULL;
}
int main(void)
{
    struct Task task = {0};
    pthread_mutex_lock(&handles);
    pthread_create(&task.thread, NULL, rewriting, &task);
    pthread_t started = task.thread;
    pthread_mutex_unlock(&handles);
    pthread_join(started, NULL);
    return shared;
}
