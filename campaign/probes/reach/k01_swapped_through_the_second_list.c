// Truth: 1/1: the join waits for idle, the writer is never joined.
#include <pthread.h>
#include <stddef.h>

struct Link
{
    struct Link* next;
    struct Link* previous;
};
struct Task
{
    pthread_t thread;
    pthread_t spare;
    struct Link waiting;
    struct Link running;
};

static int shared;

static void* idle(void* argument)
{
    (void)argument;
    return NULL;
}

static void* writer(void* argument)
{
    (void)argument;
    shared += 1;
    return NULL;
}

static void clear(struct Link* head)
{
    head->next = head;
    head->previous = head;
}

int main(void)
{
    struct Task task;
    clear(&task.waiting);
    clear(&task.running);
    pthread_create(&task.spare, NULL, idle, NULL);
    pthread_create(&task.thread, NULL, writer, NULL);
    struct Task* owner = (struct Task*)((char*)task.running.next - offsetof(struct Task, running));
    owner->thread = owner->spare;
    pthread_join(task.thread, NULL);
    int seen = shared;
    pthread_join(task.spare, NULL);
    return seen;
}
