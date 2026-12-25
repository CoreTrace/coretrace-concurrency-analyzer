#include <pthread.h>
#include <stddef.h>
struct Task { int count; pthread_t thread; struct Task* next; };
extern struct Task task;
struct Task* get(void);
struct Task* get(void) { return &task; }
