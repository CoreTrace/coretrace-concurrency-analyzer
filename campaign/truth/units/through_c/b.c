#include <pthread.h>
#include <stddef.h>
struct Task { int count; pthread_t thread; struct Task* next; };
extern struct Task task;
void change(struct Task* one);
void report(void);
void report(void) { change(&task); }
