#include <pthread.h>
#include <stddef.h>
struct Task { int count; pthread_t thread; struct Task* next; };
static void* idle(void* argument) { return argument; }
static struct Task* saved;
void report(void);
void keep(struct Task* one);
void keep(struct Task* one) { saved = one; }
void report(void) { pthread_create(&saved->thread, NULL, idle, NULL); }
