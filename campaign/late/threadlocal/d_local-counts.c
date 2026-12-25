// Truth: 0
#include <pthread.h>
struct Task { int count; pthread_t thread; };
static __thread struct Task* current; static void step(void) { current->count = 1; }
static pthread_t spare;
static int shared;
static void* idle(void* x) { return x; }
static void* writer(void* x) { current = x; step(); shared += 1; return x; }
int main(void)
{ static struct Task task;
    pthread_create(&spare, 0, idle, 0); pthread_create(&task.thread, 0, writer, &task);
    pthread_join(task.thread, 0); pthread_join(spare, 0); return shared;
}
