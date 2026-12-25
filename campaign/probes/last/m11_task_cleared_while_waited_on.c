// Truth: 1/?
#include <pthread.h>
#include <semaphore.h>
#include <stdlib.h>
#include <string.h>
struct Task { int count; pthread_mutex_t lock; pthread_cond_t ready; pthread_rwlock_t gate; sem_t slots; };

static void* work(void* argument)
{
    struct Task* mine = argument;
    pthread_mutex_lock(&mine->lock); pthread_cond_wait(&mine->ready, &mine->lock); pthread_mutex_unlock(&mine->lock);
    return NULL;
}
static struct Task task;
int main(void)
{
    
    pthread_t thread;
    pthread_mutex_init(&task.lock, NULL);
    pthread_cond_init(&task.ready, NULL);
    pthread_create(&thread, NULL, work, &task);
    memset(&task, 0, sizeof task);
    pthread_join(thread, NULL);
    return 0;
}
