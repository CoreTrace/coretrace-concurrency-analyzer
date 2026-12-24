#include <pthread.h>
#include <stddef.h>
struct Task { int count; pthread_t thread; struct Task* next; };
static void* idle(void* argument) { return argument; }
extern struct Task task;
void report(void);
void report(void) { pthread_create(&task.thread, NULL, idle, NULL); }
