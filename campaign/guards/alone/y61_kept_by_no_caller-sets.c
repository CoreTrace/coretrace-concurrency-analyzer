// Truth: 1
#include <pthread.h>
struct task { int count; pthread_t thread; };
static struct task* kept;
static int shared;
extern pthread_t spare;
static void* writer(void* a) { kept->thread = spare; shared += 1; return a; }
int run(struct task* task) { kept = task; pthread_create(&task->thread, 0, writer, 0); pthread_join(task->thread, 0); return shared; }
