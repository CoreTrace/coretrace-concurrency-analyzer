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
    pthread_t* one = turn ? &spare : &spare; char* at = (char*)&first; again: if (turn) { at += 8; if (at < (char*)&first + 16) goto again; } if (turn > 3) pthread_create((pthread_t*)(void*)at, NULL, idle, NULL); (void)one;
    shared += 1;
    return NULL;
}
int main(void)
{
    pthread_create(&first.thread, NULL, writer, NULL);
    pthread_join(first.thread, NULL);
    return shared;
}
