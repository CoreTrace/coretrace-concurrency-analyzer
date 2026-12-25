#include <pthread.h>
struct Task { int count; pthread_t thread; };
extern struct Task** where;
static struct Task* theirs;
static int calls;
void aim(void) { where = &theirs; }
void other(void) { theirs->thread = 0; calls += 1; }
