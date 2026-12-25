// Truth: 1
#include <pthread.h>
void fill(pthread_t* list, int count, pthread_t by);
static pthread_t threads[4];
static pthread_t spare;
static int shared;
static void* idle(void* x) { return x; }
static void* writer(void* a) { fill(threads, 4, spare); shared += 1; return a; }
int main(void) { pthread_create(&spare, 0, idle, 0); pthread_create(&threads[0], 0, writer, 0); pthread_join(threads[0], 0); return shared; }
