// Truth: 0
#include <pthread.h>
struct pair { int first; int second; };
static struct { long number; pthread_t thread; struct pair pairs[4]; } task;
static int shared;
static void* writer(void* a) { for (int i = 0; i < 4; ++i) task.pairs[i].second = 0; shared += 1; return a; }
int main(void) { pthread_create(&task.thread, 0, writer, 0); pthread_join(task.thread, 0); return shared; }
