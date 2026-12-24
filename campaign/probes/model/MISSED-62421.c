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
static void f2(struct Task* t, struct Task* o, int on, int depth)
{
    (void)o;
    (void)on;
    (void)depth;
    if (depth > 0)
    {
        f2(o, t, on, depth - 1);
        return;
    }
    pthread_create(&t->thread, NULL, through_self, t);
    pthread_create(&o->thread, NULL, valuing, o);
}
static void f1(struct Task* t, struct Task* o, int on, int depth)
{
    (void)o;
    (void)on;
    (void)depth;
    if (!on)
    {
        pthread_create(&o->thread, NULL, plain, t);
    }
    if (!on)
    {
        f2(t, t, on, 0);
    }
}
static void f0(struct Task* t, struct Task* o, int on, int depth)
{
    (void)o;
    (void)on;
    (void)depth;
    if (depth > 0)
    {
        f0(o, o, on, depth - 1);
        return;
    }
    if (!on)
    {
        f2(t, o, on, 0);
    }
    f1(t, o, 1, 1);
}
int main(void)
{
    struct Task A = {0};
    struct Task B = {0};
    int seen = 0;
    pthread_create(&A.spare, NULL, idle, NULL);
    pthread_create(&B.spare, NULL, idle, NULL);
    pthread_create(&B.thread, NULL, rewriting, &B);
    pthread_join(B.thread, NULL);
    seen += shared;
    return seen;
}
