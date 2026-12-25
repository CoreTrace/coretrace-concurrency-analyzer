// Truth: 0
#include <pthread.h>
struct Task { int before; int count; pthread_t thread; };
static struct Task task; static struct Task* table[2];
static pthread_t spare;
static int shared;
static void* idle(void* x) { return x; }
static void* writer(void* x) { table[0]->count = 1; shared += 1; return x; }
int main(void)
{
    table[0] = &task;
    pthread_create(&spare, 0, idle, 0); pthread_create(&task.thread, 0, writer, &task);
    pthread_join(task.thread, 0); pthread_join(spare, 0); return shared;
}
