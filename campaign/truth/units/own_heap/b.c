#include <pthread.h>
#include <stddef.h>
struct Task { int count; pthread_t thread; struct Task* next; };
#include <stdlib.h>
static int* buffer;
void report(void);
void report(void) { if (buffer == NULL) buffer = calloc(4, sizeof *buffer); if (buffer != NULL) buffer[1] += 1; }
