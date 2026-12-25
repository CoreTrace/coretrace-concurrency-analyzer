#include <pthread.h>
#include <stddef.h>
struct Task { int count; pthread_t thread; struct Task* next; };
extern struct Task task;
extern struct Task* table[2];
struct Task* table[2] = {NULL, &task};
