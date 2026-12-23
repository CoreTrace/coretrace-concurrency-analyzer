// Truth: 0
#include <pthread.h>
#include <stddef.h>
struct Task { int count; pthread_t thread; int items[4]; struct Task* next; };
extern int turn;
static struct Task first, second;
static pthread_t spare;
static int shared;
static void* idle(void* argument) { return argument; }
static void* writer(void* argument)
{
    (void)argument;
    extern void fill(int*); struct Task* one = turn ? &second : &first; one->items[0] = 1; one->items[3] = 2;
    shared += 1;
    return NULL;
}
int main(void)
{
    pthread_create(&first.thread, NULL, writer, NULL);
    pthread_join(first.thread, NULL);
    return shared;
}
