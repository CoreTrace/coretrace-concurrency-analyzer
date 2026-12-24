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
    pthread_join(t->thread, NULL);
    pthread_create(&t->thread, NULL, through_self, t);
    if (!on)
    {
        pthread_create(&t->thread, NULL, plain, t);
    }
}
static void f1(struct Task* t, struct Task* o, int on, int depth)
{
    (void)o;
    (void)on;
    (void)depth;
    if (depth > 0)
    {
        f1(o, o, on, depth - 1);
        return;
    }
    pthread_t mine;
    pthread_create(&mine, NULL, idle, NULL);
    f2(t, o, 0, 0);
    pthread_create(&t->thread, NULL, valuing, o);
    pthread_create(&t->thread, NULL, rewriting, o);
    pthread_join(mine, NULL);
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
    pthread_create(&t->thread, NULL, plain, t);
}
int main(void)
{
    struct Task A = {0};
    struct Task B = {0};
    int seen = 0;
    A.self = &B;
    B.self = &B;
    pthread_create(&A.spare, NULL, idle, NULL);
    pthread_create(&B.spare, NULL, idle, NULL);
    seen += shared;
    pthread_create(&A.thread, NULL, rewriting, &A);
    f0(&A, &A, 0, 1);
    pthread_join(A.thread, NULL);
    seen += shared;
    return seen;
}
