#include <pthread.h>
#include <stddef.h>
struct Task { int count; pthread_t thread; struct Task* next; };
static void* idle(void* argument) { return argument; }
extern struct Task task;
void report(void);
static void change(void) { pthread_create(&task.thread, NULL, idle, NULL); }
static void (*volatile hook)(void) = change;
void report(void) { hook(); }
