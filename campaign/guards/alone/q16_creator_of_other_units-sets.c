// Truth: 1
// The thread leaves in its task a second pointer to it, and other units reach the task by seen. One
// may call start with a function of its own, which replaces the handle before the join reads it.
#include <pthread.h>
struct Task { struct Task* self; struct Task* next; int count; pthread_t thread; };
static struct Task task;
struct Task* seen;
static int shared, steps;
static void* writer(void* x) { struct Task* mine = x; mine->next = mine->self; shared += 1; return 0; }
static void count(void) { steps += 1; }
int start(void (*step)(void))
{
    task.self = &task; seen = &task;
    pthread_create(&task.thread, 0, writer, &task);
    step();
    pthread_join(task.thread, 0);
    return shared;
}
int main(void) { return start(count); }
