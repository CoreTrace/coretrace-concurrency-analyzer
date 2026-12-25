// Truth: 1
#include <pthread.h>
struct Task { int count; pthread_t thread; };
static struct Task task;
static pthread_t spare;
static int shared;
void other(void);
static void* idle(void* a) { return a; }
static void moves(void) { task.thread = spare; }
void (*const hooks[1])(void) = {moves};
static void* writer(void* a) { other(); shared += 1; return a; }
int main(void) { pthread_create(&spare, 0, idle, 0); pthread_create(&task.thread, 0, writer, 0); pthread_join(task.thread, 0); pthread_join(spare, 0); return shared; }
