#include <pthread.h>
struct Task { int count; pthread_t thread; };
static struct Task* kept;
static void change(void) { kept->thread = 0; }
void reset(struct Task* one) { kept = one; change(); }
