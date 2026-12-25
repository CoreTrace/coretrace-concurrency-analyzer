#include <pthread.h>
#include <stddef.h>
struct Task { int count; pthread_t thread; struct Task* next; };
static struct Task* first;
void enroll(struct Task* one);
struct Task* enrolled(void);
void enroll(struct Task* one) { first = one; }
struct Task* enrolled(void) { return first; }
