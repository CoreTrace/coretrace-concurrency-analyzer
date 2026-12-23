// The creation reads a negative counter as an unsigned byte, the join as it is: slots 0 to 99 hold
// other threads, and the writers of slots 256 to 355 are never joined. Truth: 1 race.
#include <pthread.h>
#include <stddef.h>
static int shared;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static void* idle(void* a) { (void)a; return NULL; }
static void* writer(void* a) { (void)a; pthread_mutex_lock(&lock); shared += 1; pthread_mutex_unlock(&lock); return NULL; }

int main(void)
{
    pthread_t threads[400];
    for (int k = 0; k < 100; ++k)
        pthread_create(&threads[k], NULL, idle, NULL);
    for (signed char i = -100; i < 100; ++i)
        pthread_create(&threads[100 + (unsigned char)i], NULL, writer, NULL);
    for (signed char j = -100; j < 100; ++j)
        pthread_join(threads[100 + j], NULL);
    return shared;
}
