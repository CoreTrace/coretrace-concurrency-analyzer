// Truth: 0
#include <pthread.h>
struct task { int count; pthread_t thread; };
static struct task* kept;
static int shared;
static void* writer(void* a) { kept->count = 1; shared += 1; return a; }
int run(struct task* task) { kept = task; pthread_create(&task->thread, 0, writer, 0); pthread_join(task->thread, 0); return shared; }
