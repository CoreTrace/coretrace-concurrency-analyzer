// Truth: 1
#include <pthread.h>
struct Task { int numbers[4]; pthread_t thread; };
static struct Task task; static int shared; static int* where;
void clear(int* numbers, int i);
static void* writer(void* a) { clear(where, 1); shared += 1; return a; }
int main(void) { where = (int*)&task.thread; pthread_create(&task.thread, 0, writer, 0); pthread_join(task.thread, 0); return shared; }
