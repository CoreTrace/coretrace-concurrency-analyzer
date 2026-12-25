#include <pthread.h>
struct Task { int count; pthread_t thread; };
extern struct Task** where;
extern pthread_t spare;
static struct Task* theirs;
static int calls;
void aim(void) { where = &theirs; }
void other(void) { theirs->thread = spare; calls += 1; }
