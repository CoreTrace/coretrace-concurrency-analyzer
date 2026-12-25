// Truth: 0
#include <pthread.h>
struct task { pthread_t threads[4]; int index; };
static int shared;
static void* idle(void* a) { return a; }
static void* writer(void* a) { struct task* task = a; pthread_create(&task->threads[task->index], 0, idle, 0); pthread_join(task->threads[task->index], 0); shared += 1; return a; }
int main(void) { struct task task = {{0}, 1}; pthread_create(&task.threads[0], 0, writer, &task); pthread_join(task.threads[0], 0); return shared; }
