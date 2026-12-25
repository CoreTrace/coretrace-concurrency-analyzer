// Truth: 1
#include <pthread.h>
struct Task { int count; pthread_t thread; };
static struct Task task; static __thread struct Task* current;
static pthread_t spare;
static int shared;
static void* idle(void* x) { return x; }
static void* writer(void* x) { current = x; current->thread = spare; shared += 1; return x; }
int main(void)
{
    pthread_create(&spare, 0, idle, 0); pthread_create(&task.thread, 0, writer, &task);
    pthread_join(task.thread, 0); pthread_join(spare, 0); return shared;
}
