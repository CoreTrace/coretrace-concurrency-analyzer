#include <pthread.h>
struct Task { int count; pthread_t thread; };
static int where = 2;
void reset(struct Task* one) { ((int*)one)[where] = 0; }
