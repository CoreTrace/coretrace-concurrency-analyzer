// Truth: nothing, run joins what it starts.
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>

struct node { int count; struct node* next; };
struct worker { int value; pthread_t thread; struct node* list; struct worker* self; };
struct pool { int count; pthread_t threads[4]; struct node* list; };
void note(void); void note_of(void* what);
static int shared[4]; static int total; static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static struct worker* current; static pthread_t last;
static struct node second; static struct node first = {0, &second};
static void* work(void* argument)
{
    struct pool* pool = argument;
    (void)pool;
    pthread_mutex_lock(&lock);
    pool->list->next->count += 1;
    pthread_mutex_unlock(&lock);
    pthread_mutex_lock(&lock);
    total += 1;
    pthread_mutex_unlock(&lock);
    return NULL;
}
static void start(struct pool* pool)
{
    for (int i = 0; i < 4; ++i)
        pthread_create(&pool->threads[i], NULL, work, pool);
}
static void run(void)
{
    struct pool pool = {0};
    pool.list = &first;
    start(&pool);
    for (int i = 0; i < 4; ++i)
        pthread_join(pool.threads[i], NULL);
}
int main(void)
{
    run();
    return total;
}
