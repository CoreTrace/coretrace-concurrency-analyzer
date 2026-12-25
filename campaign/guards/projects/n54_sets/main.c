// Truth: 1
#include <pthread.h>
struct Task { int count; pthread_t thread; };
struct Task task;
static pthread_t first;
pthread_t* view = &first;
static pthread_t spare;
static int shared;
void aim(void);
static void* idle(void* x) { return x; }
static void* writer(void* x) { *view = spare; shared += 1; return x; }
int main(void)
{
    aim();
    pthread_create(&spare, 0, idle, 0); pthread_create(&task.thread, 0, writer, 0);
    pthread_join(task.thread, 0); pthread_join(spare, 0); return shared;
}
