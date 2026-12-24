// Truth: 1
#include <pthread.h>
#include <stddef.h>
#include <stdlib.h>
struct Task { int count; char text[8]; pthread_t thread; struct Task* next; };
static pthread_mutex_t guard = PTHREAD_MUTEX_INITIALIZER;
static int shared;
static pthread_t spare;
static void* idle(void* argument) { return argument; }
static void* work(void* argument)
{
    struct Task* mine = argument;
    pthread_mutex_lock(&guard); mine->thread = spare; pthread_mutex_unlock(&guard);
    pthread_mutex_lock(&guard);
    shared += 1;
    pthread_mutex_unlock(&guard);
    return NULL;
}
int main(void)
{
    struct Task* list = NULL;
    for (int i = 0; i < 2; ++i) { struct Task* one = calloc(1, sizeof *one); if (one == NULL) abort(); one->next = list; list = one; pthread_create(&one->thread, NULL, work, one); }
    while (list != NULL) { struct Task* next = list->next; pthread_join(list->thread, NULL); free(list); list = next; }
    return shared;
}
