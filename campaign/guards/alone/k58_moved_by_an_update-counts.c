// Truth: 0
#include <pthread.h>
#include <stddef.h>
struct Task { long count; pthread_t thread; };
static struct Task task;
static char* kept;
static long number;
static pthread_t spare;
static int shared;
static void* idle(void* x) { return x; }
static void* writer(void* x) { *(long*)kept = 1; shared += 1; return x; }
int main(void)
{
    kept = (char*)&task;
    __atomic_fetch_add(&number, 1, __ATOMIC_SEQ_CST);
    pthread_create(&spare, 0, idle, 0); pthread_create(&task.thread, 0, writer, 0);
    pthread_join(task.thread, 0); pthread_join(spare, 0); return shared + (int)number;
}
