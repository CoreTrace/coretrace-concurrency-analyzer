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
    pthread_create(&t->thread, NULL, valuing, t);
    pthread_create(&o->thread, NULL, rewriting, o);
}
static void f1(struct Task* t, struct Task* o, int on, int depth)
{
    (void)o;
    (void)on;
    (void)depth;
    f2(o, o, on, 0);
    for (int i = 0; i < 1; ++i)
    {
        pthread_join(o->thread, NULL);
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
    pthread_create(&t->thread, NULL, plain, t);
}
static struct Task A;
static struct Task B;
int main(void)
{
    int seen = 0;
    A.self = &A;
    B.self = &A;
    pthread_create(&A.spare, NULL, idle, NULL);
    pthread_create(&B.spare, NULL, idle, NULL);
    f1(&B, &B, 1, 1);
    pthread_create(&A.thread, NULL, rewriting, &A);
    seen += shared;
    return seen;
}
