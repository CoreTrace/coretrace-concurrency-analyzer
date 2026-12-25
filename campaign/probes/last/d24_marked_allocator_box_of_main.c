// Truth: 1/1
// As d20, with an allocator whose result clang marks as aliasing nothing, as glibc's malloc is.
#include <pthread.h>
#include <stddef.h>
struct Task { int count; pthread_t thread; };
void* fresh(size_t size) __attribute__((malloc));
static int shared;
static pthread_t spare;
static void* rest(void* argument) { return argument; }
static void* work(void* argument)
{
    struct Task** at = argument;
    (*at)->thread = spare;
    shared += 1;
    return NULL;
}
int main(void)
{
    struct Task task;
    task.count = 0;
    pthread_create(&spare, NULL, rest, NULL);
    struct Task** box = fresh(sizeof *box);
    *box = &task;
    pthread_create(&task.thread, NULL, work, box);
    pthread_join(task.thread, NULL);
    return shared;
}
