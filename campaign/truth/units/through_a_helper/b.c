#include <pthread.h>
#include <stddef.h>
struct Task { int count; pthread_t thread; struct Task* next; };
static void* idle(void* argument) { return argument; }
extern struct Task task;
void report(void);
static void change(struct Task* one) { pthread_create(&one->thread, NULL, idle, NULL); }
void report(void) { change(&task); }
