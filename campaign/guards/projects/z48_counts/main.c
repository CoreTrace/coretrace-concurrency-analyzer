// Truth: 0
#include <pthread.h>
struct Task { int numbers[4]; pthread_t thread; };
static struct Task task;
static pthread_t spare;
static int shared;
static int* where;
void copy(int* numbers, const int* from, int count);
static void* idle(void* x) { return x; }
static void* writer(void* a) { copy(where, (const int*)&spare, 2); shared += 1; return a; }
int main(void)
{
    where = task.numbers;
    pthread_create(&spare, 0, idle, 0); pthread_create(&task.thread, 0, writer, 0);
    pthread_join(task.thread, 0); pthread_join(spare, 0); return shared;
}
