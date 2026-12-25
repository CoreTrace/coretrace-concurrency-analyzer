// Truth: 0
#include <pthread.h>
#include <stddef.h>
#include <string.h>
struct Item { int value; int weight; };
struct Task { int count; char text[16]; int items[4]; struct Item pairs[4]; pthread_t thread; int after[4]; struct Task* self; };
static struct Task task;
static struct Task* current = &task;
static pthread_t spare;
static void* idle(void* argument) { return argument; }
static void fill(int* one, int n) { for (int i = 0; i < n; ++i) one[i] = i; }
static void walk(char* at) { while (*at != 0) *at++ = 'x'; }
static int shared;
static void* writer(void* argument)
{
    (void)argument;
    for (struct Item* one = (*current).pairs; one < (*current).pairs + 4; ++one) one->value = 1;
    shared += 1;
    return NULL;
}
int main(void)
{
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_join(task.thread, NULL);
    return shared;
}
