// Truth: 1
#include <pthread.h>
#include <stddef.h>
struct Task { long before; int count; pthread_t thread; };
static struct Task task;
static pthread_t spare;
static int shared;
static void* idle(void* a) { return a; }
static void reset(int* count) { struct Task* t = (struct Task*)((char*)count - offsetof(struct Task, count)); t->thread = spare; }
static void* writer(void* a) { reset(&task.count); shared += 1; return a; }
int main(void) { pthread_create(&spare, 0, idle, 0); pthread_create(&task.thread, 0, writer, 0); pthread_join(task.thread, 0); pthread_join(spare, 0); return shared; }
