#include <pthread.h>
struct Task { int count; pthread_t thread; };
__attribute__((weak)) void reset(struct Task* one) { one->count = 0; }
