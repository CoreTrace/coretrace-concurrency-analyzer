#include <pthread.h>
struct Task { int count; pthread_t thread; };
static struct Task* kept;
static void change(void) { kept->count = 1; }
void reset(struct Task* one) { kept = one; change(); }
