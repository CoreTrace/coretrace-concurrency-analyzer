// Truth: 0/0
#include <pthread.h>
#include <stddef.h>
struct table { int number; pthread_t* handles; pthread_t* others; };
static struct table table;
static struct table* where = &table;
static pthread_mutex_t guard = PTHREAD_MUTEX_INITIALIZER;
static int shared;
static pthread_t* current(void) { return where->others; }
static void* idle(void* argument) { return argument; }
static void* writer(void* argument)
{
    pthread_mutex_lock(&guard);
    shared += 1;
    pthread_mutex_unlock(&guard);
    return argument;
}
int main(void)
{
    pthread_t spare;
    pthread_t handles[2];
    pthread_t others[2];
    where->handles = handles;
    where->others = others;
    pthread_create(&spare, NULL, idle, NULL);
    for (int i = 0; i < 2; ++i)
        pthread_create(&handles[i], NULL, writer, NULL);
    *current() = spare;
    for (int i = 0; i < 2; ++i)
        pthread_join(handles[i], NULL);
    pthread_join(spare, NULL);
    return shared;
}
