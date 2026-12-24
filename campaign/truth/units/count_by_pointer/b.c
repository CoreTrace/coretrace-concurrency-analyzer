#include <pthread.h>
#include <stddef.h>
struct Task { int count; pthread_t thread; struct Task* next; };
extern struct Task task;
void report(void);
static void add(int* count) { *count += 1; }
void report(void) { add(&task.count); }
