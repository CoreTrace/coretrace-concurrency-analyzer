// Truth: 1/0 waits reads the deadline the thread writes without the lock
#include <pthread.h>
#include <stddef.h>
#include <time.h>
struct Task { pthread_mutex_t lock; pthread_cond_t changed; struct timespec until; int done; };
static struct Task task = {PTHREAD_MUTEX_INITIALIZER, PTHREAD_COND_INITIALIZER, {0, 0}, 0};
static void* worker(void* argument) { struct Task* t = argument; t->until.tv_sec = 5; return NULL; }
static void waits(struct Task* t) { pthread_mutex_lock(&t->lock); pthread_cond_timedwait(&t->changed, &t->lock, &t->until); pthread_mutex_unlock(&t->lock); }
int main(void) {
    pthread_t thread;
    pthread_create(&thread, NULL, worker, &task);
    waits(&task);
    pthread_join(thread, NULL);
    return 0;
}
