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
static struct worker one;
static void* work(void* argument)
{
    struct worker* worker = argument;
    (void)worker;
    pthread_mutex_lock(&lock);
    current = (struct worker*)argument;
    pthread_mutex_unlock(&lock);
    pthread_mutex_lock(&lock);
    total += 1;
    pthread_mutex_unlock(&lock);
    return NULL;
}
static void start(struct worker* worker)
{
    pthread_create(&worker->thread, NULL, work, worker);
}
static void run(void)
{
    one.list = &first;
    one.self = &one;
    start(&one);
    pthread_join(one.thread, NULL);
}
int main(void)
{
    run();
    return total;
}
