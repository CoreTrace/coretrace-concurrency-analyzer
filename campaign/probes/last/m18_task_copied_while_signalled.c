// Truth: 1/?
#include <pthread.h>
#include <semaphore.h>
#include <stdlib.h>
#include <string.h>
struct Task { int count; pthread_mutex_t lock; pthread_cond_t ready; pthread_rwlock_t gate; sem_t slots; };
static void post(struct Task* one) { sem_post(&one->slots); }
static void take(struct Task* one) { sem_wait(&one->slots); }
static void ring(struct Task* one) { pthread_cond_signal(&one->ready); }
static void on(pthread_cond_t* one) { pthread_cond_broadcast(one); }
static void both(struct Task* one) { ring(one); post(one); }
static void far(struct Task* one) { on(&one->ready); }
static void* work(void* argument)
{
    struct Task* mine = argument;
    ring(mine);
    return NULL;
}
static struct Task task;
int main(void)
{
    
    pthread_t thread;
    pthread_mutex_init(&task.lock, NULL);
    pthread_cond_init(&task.ready, NULL);
    pthread_create(&thread, NULL, work, &task);
    struct Task copy = task; (void)copy;
    pthread_join(thread, NULL);
    return 0;
}
