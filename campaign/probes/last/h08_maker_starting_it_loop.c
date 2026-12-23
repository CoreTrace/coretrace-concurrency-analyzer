// Truth: 1/1
#include <pthread.h>
#include <stdlib.h>
struct Task { int count; pthread_t thread; struct Task* next; };
static int shared;
static pthread_mutex_t guard = PTHREAD_MUTEX_INITIALIZER;
static void* work(void* argument)
{
    struct Task* mine = argument;
    mine->count += 1;
    
    pthread_mutex_lock(&guard);
    shared += 1;
    pthread_mutex_unlock(&guard);
    return NULL;
}
static struct Task* make(void) { struct Task* one = malloc(sizeof *one); if (one == NULL) abort(); one->count = 0; one->next = NULL; return one; }
static void start(struct Task* one) { pthread_create(&one->thread, NULL, work, one); }
static void stop(struct Task* one) { pthread_join(one->thread, NULL); }
static struct Task* launch(void) { struct Task* one = make(); start(one); return one; }
int main(int argc, char** argv)
{
    (void)argv;
    (void)argc;
    struct Task* a = NULL; for (int i = 0; i < 2; ++i) a = launch(); stop(a);
    return shared;
}
