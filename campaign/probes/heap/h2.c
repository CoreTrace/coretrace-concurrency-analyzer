// Truth: 0/0 a heap task known to a static pointer, whose thread calls another unit, joined then freed through the pointer
#include <pthread.h>
#include <stdlib.h>
struct Task { int count; pthread_t thread; };
void report(void);
static struct Task* current;
static int shared;
static void* writer(void* argument) { (void)argument; report(); shared += 1; return NULL; }
int main(void) {
    struct Task* task = malloc(sizeof *task);
    if (task == NULL) return 1;
    current = task;
    pthread_create(&task->thread, NULL, writer, NULL);
    pthread_join(task->thread, NULL);
    free(current);
    return shared;
}
