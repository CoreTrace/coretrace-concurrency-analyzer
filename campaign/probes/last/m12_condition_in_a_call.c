// Truth: 1/?
#include <pthread.h>
#include <semaphore.h>
#include <stdlib.h>
#include <string.h>
struct Task { int count; pthread_mutex_t lock; pthread_cond_t ready; pthread_rwlock_t gate; sem_t slots; };
static void raise_ready(struct Task* one) { pthread_cond_signal(&one->ready); }
static void* work(void* argument)
{
    struct Task* mine = argument;
    raise_ready(mine);
    return NULL;
}
static struct Task task;
int main(void)
{
    
    pthread_t thread;
    pthread_mutex_init(&task.lock, NULL);
    pthread_cond_init(&task.ready, NULL);
    pthread_create(&thread, NULL, work, &task);
    pthread_cond_destroy(&task.ready);
    pthread_join(thread, NULL);
    return 0;
}
