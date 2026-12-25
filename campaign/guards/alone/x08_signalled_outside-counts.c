// Truth: 0
#include <pthread.h>
static struct { pthread_mutex_t lock; pthread_cond_t ready; int go; } gate = {PTHREAD_MUTEX_INITIALIZER, PTHREAD_COND_INITIALIZER, 0};
static pthread_t thread;
static void* writer(void* x)
{
    pthread_mutex_lock(&gate.lock); gate.go = 1; pthread_mutex_unlock(&gate.lock);
    pthread_cond_signal(&gate.ready); return x;
}
int main(void)
{
    pthread_create(&thread, 0, writer, 0);
    pthread_mutex_lock(&gate.lock); while (!gate.go) pthread_cond_wait(&gate.ready, &gate.lock); pthread_mutex_unlock(&gate.lock);
    pthread_join(thread, 0); return 0;
}
