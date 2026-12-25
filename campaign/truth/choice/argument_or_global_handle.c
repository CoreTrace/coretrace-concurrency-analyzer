// Truth: 1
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
    struct Task* one = argument != NULL ? (struct Task*)argument : &second; pthread_create(&one->thread, NULL, idle, NULL);
    shared += 1;
    return NULL;
}
int main(void)
{
    pthread_create(&first.thread, NULL, writer, &first);
    pthread_join(first.thread, NULL);
    return shared;
}
