#include <pthread.h>
struct Task { int count; pthread_t thread; };
static struct Task* theirs;
static int calls;
void aim(void) { theirs = 0; }
void other(void) { calls += 1; }
