#include <pthread.h>
#include <stddef.h>
struct Task { pthread_t thread; pthread_t spare; };
static int shared;
void* other(void);
static pthread_mutex_t handles = PTHREAD_MUTEX_INITIALIZER;
static void* rewriting(void* argument)
{
    struct Task* task = argument;
    pthread_t me = (pthread_t)other();
    (void)me;
    pthread_mutex_lock(&handles);
    task->thread = task->spare;
    pthread_mutex_unlock(&handles);
    shared += 1;
    return NULL;
}
static pthread_t start(struct Task* task)
{
    pthread_mutex_lock(&handles);
    pthread_create(&task->thread, NULL, rewriting, task);
    pthread_t started = task->thread;
    pthread_mutex_unlock(&handles);
    return started;
}
int main(void)
{
    struct Task task = {0};
    pthread_t started = start(&task);
    pthread_join(started, NULL);
    return shared;
}
