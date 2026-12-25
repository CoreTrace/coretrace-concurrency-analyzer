// Truth: 1
#include <pthread.h>
struct Task { int count; pthread_t* where; pthread_t saved; pthread_t thread; };
static struct Task task;
static pthread_t spare;
static int shared, picked;
static void* idle(void* x) { return x; }
static void put(struct Task* one, int kept) { pthread_t* where = kept ? &one->saved : one->where; *where = spare; }
static void* writer(void* x) { put(&task, picked); shared += 1; return x; }
int main(void)
{
    task.where = &task.thread;
    pthread_create(&spare, 0, idle, 0); pthread_create(&task.thread, 0, writer, 0);
    pthread_join(task.thread, 0); pthread_join(spare, 0); return shared;
}
