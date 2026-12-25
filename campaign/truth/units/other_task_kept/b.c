#include <pthread.h>
#include <stddef.h>
struct Task { int count; pthread_t thread; struct Task* next; };
static struct Task* saved;
void report(void);
void keep(struct Task* one);
void keep(struct Task* one) { saved = one; }
void report(void) { saved->count += 1; }
