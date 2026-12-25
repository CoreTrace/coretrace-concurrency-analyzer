// Truth: 0
#include <pthread.h>
struct task { int count; pthread_t thread; };
static int shared;
static void put(char* to) { if (to[0] == 'a') to[0] = 'b'; }
static void* writer(void* a) { put("text"); shared += 1; return a; }
static int run(struct task* task) { pthread_create(&task->thread, 0, writer, 0); pthread_join(task->thread, 0); return shared; }
int (*hook)(struct task*) = run;
static struct task one;
int main(void) { return hook(&one); }
