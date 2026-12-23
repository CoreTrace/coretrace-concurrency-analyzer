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
    if (on)
    {
        pthread_join(t->thread, NULL);
        pthread_create(&t->thread, NULL, valuing, t->self);
    }
    pthread_join(t->thread, NULL);
    pthread_create(&t->thread, NULL, through_self, t);
}
static void f1(struct Task* t, struct Task* o, int on, int depth)
{
    (void)o;
    (void)on;
    (void)depth;
    f2(o, t, 0, 0);
    pthread_create(&o->thread, NULL, rewriting, t);
}
static void f0(struct Task* t, struct Task* o, int on, int depth)
{
    (void)o;
    (void)on;
    (void)depth;
    if (depth > 0)
    {
        f0(t, o, on, depth - 1);
        return;
    }
    pthread_create(&o->thread, NULL, rewriting, t);
    pthread_join(o->thread, NULL);
    if (!on)
    {
        f1(t, o, 0, 0);
    }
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
    pthread_create(&B.thread, NULL, through_self, &A);
    f1(&A, &B, 1, 2);
    seen += shared;
    return seen;
}
