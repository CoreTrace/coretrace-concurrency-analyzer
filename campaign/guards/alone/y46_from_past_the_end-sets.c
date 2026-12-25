// Truth: 1
#include <pthread.h>
struct task { int count; pthread_t thread; };
static struct task task;
static struct task* end;
static pthread_t spare;
static int shared;
static void* idle(void* a) { return a; }
static void* writer(void* a) { end[-1].thread = spare; shared += 1; return a; }
int main(void) { end = &task + 1; pthread_create(&spare, 0, idle, 0); pthread_create(&task.thread, 0, writer, 0); pthread_join(task.thread, 0); pthread_join(spare, 0); return shared; }
