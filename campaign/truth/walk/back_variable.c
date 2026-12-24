// Truth: 1
#include <pthread.h>
#include <stddef.h>
#include <string.h>
struct Item { int value; int weight; };
struct Task { int count; char text[16]; int items[4]; struct Item pairs[4]; pthread_t thread; int after[4]; struct Task* self; };
static struct Task task;
static pthread_mutex_t guard = PTHREAD_MUTEX_INITIALIZER;
static pthread_t spare;
static void* idle(void* argument) { return argument; }
static void on_pair(struct Item* one, int index) { struct Task* t = (struct Task*)(void*)((char*)(one - index) - offsetof(struct Task, pairs)); pthread_mutex_lock(&guard); t->thread = spare; pthread_mutex_unlock(&guard); }
static void on_text(char* at) { int n = 0; while (at[1] != 0) { ++at; ++n; } struct Task* t = (struct Task*)(void*)(at - n - offsetof(struct Task, text)); pthread_mutex_lock(&guard); t->thread = spare; pthread_mutex_unlock(&guard); }
static int shared;
static void* writer(void* argument)
{
    (void)argument;
    struct Item* one = &task.pairs[task.count & 3]; struct Task* t = (struct Task*)(void*)((char*)one - (offsetof(struct Task, pairs) + (size_t)(task.count & 3) * sizeof(struct Item))); pthread_mutex_lock(&guard); t->thread = spare; pthread_mutex_unlock(&guard);
    shared += 1;
    return NULL;
}
int main(void)
{
    pthread_create(&spare, NULL, idle, NULL);
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_mutex_lock(&guard);
    pthread_t started = task.thread;
    pthread_mutex_unlock(&guard);
    pthread_join(started, NULL);
    return shared;
}
