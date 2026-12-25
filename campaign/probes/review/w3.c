// Truth: 1/0 ceiling fills level beside the thread
#include <pthread.h>
#include <stddef.h>
struct Task { pthread_mutex_t lock; int level; };
static struct Task task = {PTHREAD_MUTEX_INITIALIZER, 0};
static void* worker(void* argument) { struct Task* t = argument; t->level += 1; return NULL; }
static void ceiling(struct Task* t) { pthread_mutex_getprioceiling(&t->lock, &t->level); }
int main(void) {
    pthread_t thread;
    pthread_create(&thread, NULL, worker, &task);
    ceiling(&task);
    pthread_join(thread, NULL);
    return 0;
}
