#include <pthread.h>
#include <stddef.h>
struct Task { int count; pthread_t thread; struct Task* next; };
static int calls[4];
static int* last;
void report(void);
void report(void) { last = &calls[1]; *last += 1; }
