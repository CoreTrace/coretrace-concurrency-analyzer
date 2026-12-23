#include <pthread.h>
#include <stddef.h>
struct Task { int count; pthread_t thread; struct Task* next; };
static void* idle(void* argument) { return argument; }
struct Task* enrolled(void);
void report(void);
void report(void) { pthread_create(&enrolled()->thread, NULL, idle, NULL); }
