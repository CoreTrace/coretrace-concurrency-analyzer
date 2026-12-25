// Truth: 0
#include <pthread.h>
struct Task { int count; pthread_t other; pthread_t saved; pthread_t thread; };
static struct Task task;
static pthread_t spare;
static int shared, picked;
static void* idle(void* x) { return x; }
static void put(struct Task* one, int kept) { pthread_t* where = kept ? &one->saved : &one->other; *where = spare; }
static void* writer(void* x) { put(&task, picked); shared += 1; return x; }
int main(void)
{
    pthread_create(&spare, 0, idle, 0); pthread_create(&task.thread, 0, writer, 0);
    pthread_join(task.thread, 0); pthread_join(spare, 0); return shared;
}
