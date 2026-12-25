// Truth: 1/0 level fills count beside the thread
#include <pthread.h>
#include <semaphore.h>
#include <stddef.h>
struct Task { sem_t ready; int count; };
static struct Task task;
static void* worker(void* argument) { struct Task* t = argument; t->count += 1; return NULL; }
static void level(struct Task* t) { sem_getvalue(&t->ready, &t->count); }
int main(void) {
    pthread_t thread;
    pthread_create(&thread, NULL, worker, &task);
    level(&task);
    pthread_join(thread, NULL);
    return 0;
}
