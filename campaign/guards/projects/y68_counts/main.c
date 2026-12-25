// Truth: 0
#include <pthread.h>
void wipe(int* list, int count);
static struct { long number; int counts[4]; pthread_t thread; } task;
static int shared;
static void* writer(void* a) { wipe(task.counts, 4); shared += 1; return a; }
int main(void) { pthread_create(&task.thread, 0, writer, 0); pthread_join(task.thread, 0); return shared; }
