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
    pthread_create(&t->thread, NULL, rewriting, t->self);
    pthread_create(&t->thread, NULL, rewriting, o);
    pthread_create(&o->thread, NULL, through_self, t);
}
static void f1(struct Task* t, struct Task* o, int on, int depth)
{
    (void)o;
    (void)on;
    (void)depth;
    if (depth > 0)
    {
        f1(t, o, on, depth - 1);
        return;
    }
    f2(o, t, 0, 1);
}
static void f0(struct Task* t, struct Task* o, int on, int depth)
{
    (void)o;
    (void)on;
    (void)depth;
    pthread_t mine;
    pthread_create(&mine, NULL, idle, NULL);
    o->self = o;
    f2(o, t, on, 1);
    for (int i = 0; i < 2; ++i)
    {
        pthread_join(t->thread, NULL);
    }
    pthread_join(mine, NULL);
}
static struct Task A;
static struct Task B;
int main(void)
{
    int seen = 0;
    A.self = &B;
    B.self = &A;
    pthread_create(&A.spare, NULL, idle, NULL);
    pthread_create(&B.spare, NULL, idle, NULL);
    seen += shared;
    f1(&B, &A, 1, 0);
    pthread_join(B.thread, NULL);
    seen += shared;
    return seen;
}
