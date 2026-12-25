#include <pthread.h>
struct Task { int count; pthread_t thread; };
static pthread_t helper;
static void* gives(void* x) { return x; }
void reset(struct Task* one)
{
    pthread_create(&helper, 0, gives, 0);
    pthread_join(helper, (void**)&one->thread);
}
