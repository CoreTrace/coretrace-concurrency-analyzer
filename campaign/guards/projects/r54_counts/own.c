#include <pthread.h>
struct Task { int count; pthread_t thread; };
void reset(struct Task* one) { one->count = 1; }
