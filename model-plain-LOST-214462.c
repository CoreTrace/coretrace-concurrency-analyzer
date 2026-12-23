#include <pthread.h>
#include <stddef.h>
struct Task { int value; pthread_t thread; pthread_t spare; struct Task* self; };
static int shared;
static void* idle(void* argument) { (void)argument; return NULL; }
static void* plain(void* argument)
{
    (void)argument;
    shared += 1;
    return NULL;
}
static void* rewriting(void* argument)
{
    struct Task* task = argument;
    task->thread = task->spare;
    shared += 1;
    return NULL;
}
static void* through_self(void* argument)
{
    struct Task* task = argument;
    task->self->thread = task->spare;
    shared += 1;
    return NULL;
}
static void* valuing(void* argument)
{
    struct Task* task = argument;
    task->value = 1;
    shared += 1;
    return NULL;
}
static void f1(struct Task* t, struct Task* o, int on, int depth)
{
    (void)o;
    (void)on;
    (void)depth;
    if (depth > 0)
    {
        f1(o, t, on, depth - 1);
        return;
    }
    if (!on)
    {
        pthread_join(t->thread, NULL);
    }
    for (int i = 0; i < 1; ++i)
    {
        pthread_create(&t->thread, NULL, through_self, t);
    }
    pthread_join(t->thread, NULL);
}
static void f0(struct Task* t, struct Task* o, int on, int depth)
{
    (void)o;
    (void)on;
    (void)depth;
    if (on)
    {
        pthread_join(o->thread, NULL);
    }
}
int main(void)
{
    struct Task A = {0};
    struct Task B = {0};
    int seen = 0;
    pthread_create(&A.spare, NULL, idle, NULL);
    pthread_create(&B.spare, NULL, idle, NULL);
    pthread_create(&B.thread, NULL, rewriting, &B);
    pthread_create(&A.thread, NULL, plain, &B);
    pthread_join(A.thread, NULL);
    pthread_join(B.thread, NULL);
    seen += shared;
    return seen;
}
