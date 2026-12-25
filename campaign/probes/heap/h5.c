// Truth: 0/0 a heap task started and joined twice by a function, whose thread calls another unit
#include <pthread.h>
#include <stdlib.h>
struct Task { int count; pthread_t thread; };
void elsewhere(void);
static int shared;
static void* work(void* argument) { (void)argument; elsewhere(); shared += 1; return NULL; }
static void start(struct Task* one) { pthread_create(&one->thread, NULL, work, NULL); }
static void stop(struct Task* one) { pthread_join(one->thread, NULL); }
static void phases(struct Task* one) { start(one); stop(one); start(one); stop(one); }
int main(void) {
    struct Task* task = malloc(sizeof *task);
    if (task == NULL) return 1;
    phases(task);
    free(task);
    return shared;
}
