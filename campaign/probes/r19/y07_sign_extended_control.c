// The control of y06: both read as they are. Truth: no race.
#include <pthread.h>
#include <stddef.h>
static int shared;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static void* idle(void* a) { (void)a; return NULL; }
static void* writer(void* a) { (void)a; pthread_mutex_lock(&lock); shared += 1; pthread_mutex_unlock(&lock); return NULL; }

int main(void)
{
    pthread_t threads[400];
    pthread_t* middle = threads + 100;
    for (signed char i = -100; i < 100; ++i)
        pthread_create(&middle[i], NULL, writer, NULL);
    for (signed char j = -100; j < 100; ++j)
        pthread_join(middle[j], NULL);
    return shared;
}
