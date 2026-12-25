// Truth: 0
#include <pthread.h>
struct Task { int count; pthread_t thread; };
static struct Task task;
static struct Task* slot;
static struct Task** where;
static pthread_t spare;
static int shared;
void other(void);
static void* idle(void* x) { return x; }
static void* writer(void* x) { other(); (*where)->count = 1; shared += 1; return x; }
int main(void)
{
    where = &slot; *where = &task;
    pthread_create(&spare, 0, idle, 0); pthread_create(&task.thread, 0, writer, 0);
    pthread_join(task.thread, 0); pthread_join(spare, 0); return shared;
}
