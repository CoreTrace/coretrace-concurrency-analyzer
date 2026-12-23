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
        f2(o, o, on, depth - 1);
        return;
    }
    if (!on)
    {
        pthread_join(t->thread, NULL);
        pthread_join(t->thread, NULL);
    }
    pthread_create(&o->thread, NULL, plain, o);
    pthread_create(&t->thread, NULL, valuing, o);
}
static void f1(struct Task* t, struct Task* o, int on, int depth)
{
    (void)o;
    (void)on;
    (void)depth;
    f2(t, o, 0, 0);
    pthread_create(&o->thread, NULL, valuing, t);
}
static void f0(struct Task* t, struct Task* o, int on, int depth)
{
    (void)o;
    (void)on;
    (void)depth;
    if (!on)
    {
        f1(t, o, on, 0);
        pthread_join(t->thread, NULL);
    }
    pthread_create(&o->thread, NULL, rewriting, t);
    pthread_create(&t->thread, NULL, rewriting, t);
}
int main(void)
{
    struct Task A = {0};
    struct Task B = {0};
    int seen = 0;
    pthread_create(&A.spare, NULL, idle, NULL);
    pthread_create(&B.spare, NULL, idle, NULL);
    f0(&A, &B, 1, 0);
    pthread_join(A.thread, NULL);
    seen += shared;
    return seen;
}
