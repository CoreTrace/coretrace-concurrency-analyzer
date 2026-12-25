#include <pthread.h>
#include <stddef.h>
struct Task { int count; pthread_t thread; struct Task* next; };
void change(void);
void report(void);
void report(void) { change(); }
