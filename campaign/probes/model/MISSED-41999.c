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
        f2(t, t, on, depth - 1);
        return;
    }
    pthread_create(&o->thread, NULL, valuing, o);
    if (!on)
    {
        pthread_create(&o->thread, NULL, rewriting, t);
        pthread_create(&o->thread, NULL, valuing, t);
    }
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
    pthread_t mine;
    pthread_create(&mine, NULL, idle, NULL);
    f2(t, t, 1, 1);
    pthread_create(&o->thread, NULL, rewriting, o);
    if (on)
    {
        pthread_join(t->thread, NULL);
        pthread_create(&t->thread, NULL, valuing, o);
    }
    pthread_join(mine, NULL);
}
static void f0(struct Task* t, struct Task* o, int on, int depth)
{
    (void)o;
    (void)on;
    (void)depth;
    pthread_t mine;
    pthread_create(&mine, NULL, idle, NULL);
    f1(o, t, 1, 1);
    pthread_join(mine, NULL);
}
static struct Task A;
static struct Task B;
int main(void)
{
    int seen = 0;
    pthread_create(&A.spare, NULL, idle, NULL);
    pthread_create(&B.spare, NULL, idle, NULL);
    f1(&B, &A, 1, 0);
    pthread_create(&A.thread, NULL, plain, &B);
    pthread_join(A.thread, NULL);
    pthread_join(B.thread, NULL);
    seen += shared;
    return seen;
}
