// Truth: 1
#include <pthread.h>
void wipe(pthread_t* list, int count);
static pthread_t threads[4];
static int shared;
static void* writer(void* a) { wipe(threads, 4); shared += 1; return a; }
int main(void) { pthread_create(&threads[0], 0, writer, 0); pthread_join(threads[0], 0); return shared; }
