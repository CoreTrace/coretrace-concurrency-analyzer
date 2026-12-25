// Truth: 1
#include <pthread.h>
struct Task { int count; pthread_t thread; };
static struct Task task;
static struct Task* kept;
static pthread_t spare;
static int shared;
static struct Task* same(struct Task* one) { return one; }
static void* idle(void* x) { return x; }
static void* writer(void* x) { kept->thread = spare; shared += 1; return x; }
int main(void)
{
    kept = same(&task);
    pthread_create(&spare, 0, idle, 0); pthread_create(&task.thread, 0, writer, 0);
    pthread_join(task.thread, 0); pthread_join(spare, 0); return shared;
}
