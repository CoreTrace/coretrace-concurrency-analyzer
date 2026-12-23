// The control: every slot filled once by the whole counter. Truth: no race.
#include <pthread.h>
#include <stddef.h>
static int shared;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static void* idle(void* a) { (void)a; return NULL; }
static void* writer(void* a) { (void)a; pthread_mutex_lock(&lock); shared += 1; pthread_mutex_unlock(&lock); return NULL; }

static pthread_t threads[300];
int main(void)
{
    union { int all; unsigned char low; } i;
    for (i.all = 0; i.all < 300; ++i.all)
        pthread_create(&threads[i.all], NULL, writer, NULL);
    for (int j = 0; j < 300; ++j)
        pthread_join(threads[j], NULL);
    return shared;
}
