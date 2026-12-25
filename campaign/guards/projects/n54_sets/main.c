// Truth: 1
#include <pthread.h>
struct Task { int count; pthread_t thread; };
static struct Task task;
static struct Task* slot;
struct Task** where = &slot;
pthread_t spare;
static int shared;
void aim(void);
void other(void);
static void* idle(void* x) { return x; }
static void* writer(void* x) { other(); shared += 1; return x; }
int main(void)
{
    aim(); *where = &task;
    pthread_create(&spare, 0, idle, 0); pthread_create(&task.thread, 0, writer, 0);
    pthread_join(task.thread, 0); return shared;
}
