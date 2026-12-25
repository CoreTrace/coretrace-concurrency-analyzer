// Truth: 0
#include <pthread.h>
#include <string.h>
struct task { char name[8]; pthread_t thread; };
static struct task task;
static int shared;
static void* writer(void* a) { memset(task.name, 0, sizeof task.name); shared += 1; return a; }
int main(void) { pthread_create(&task.thread, 0, writer, 0); pthread_join(task.thread, 0); return shared; }
