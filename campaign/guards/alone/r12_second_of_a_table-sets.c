// Truth: 1
#include <pthread.h>
struct Task { int count; pthread_t thread; };
static struct Task task;
static struct Task* table[2] = {0, &task};
static pthread_t spare;
static int shared;
static void* idle(void* x) { return x; }
static void* writer(void* x) { table[1]->thread = spare; shared += 1; return x; }
int main(void)
{
    pthread_create(&spare, 0, idle, 0); pthread_create(&task.thread, 0, writer, 0);
    pthread_join(task.thread, 0); pthread_join(spare, 0); return shared;
}
