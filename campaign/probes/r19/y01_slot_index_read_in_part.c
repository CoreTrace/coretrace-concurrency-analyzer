// The creation indexes the slots by the counter's low byte: the last 44 threads fill slots 0 to 43
// again, and the first 44 are never joined. Truth: 1 race, main's read against a writer.
#include <pthread.h>
#include <stddef.h>
static int shared;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static void* idle(void* a) { (void)a; return NULL; }
static void* writer(void* a) { (void)a; pthread_mutex_lock(&lock); shared += 1; pthread_mutex_unlock(&lock); return NULL; }

static pthread_t threads[300];
int main(void)
{
    for (int k = 256; k < 300; ++k)
        pthread_create(&threads[k], NULL, idle, NULL);
    union { int all; unsigned char low; } i;
    for (i.all = 0; i.all < 300; ++i.all)
        pthread_create(&threads[i.low], NULL, writer, NULL);
    for (int j = 0; j < 300; ++j)
        pthread_join(threads[j], NULL);
    return shared;
}
