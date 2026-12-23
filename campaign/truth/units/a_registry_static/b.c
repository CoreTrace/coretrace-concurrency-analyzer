#include <pthread.h>
#include <stddef.h>
struct Task { int count; pthread_t thread; struct Task* next; };
static void* idle(void* argument) { return argument; }
struct Registry { int size; struct Task* first; };
extern struct Registry registry;
void report(void);
void report(void) { pthread_create(&registry.first->thread, NULL, idle, NULL); }
