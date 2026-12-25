// Truth: 0 (the write after the join is ordered)
#include <pthread.h>
struct Task { int before; int count; pthread_t thread; };
static struct Task task; static struct Task* current;
static pthread_t spare;
static int shared;
static void* idle(void* x) { return x; }
static void* writer(void* x) { current->count = 1; shared += 1; return x; }
int main(void)
{
    current = &task; void* back; 
    pthread_create(&spare, 0, idle, 0); pthread_create(&task.thread, 0, writer, &task);
    pthread_join(task.thread, &back); ((struct Task*)back)->thread = spare; pthread_join(spare, 0); return shared;
}
