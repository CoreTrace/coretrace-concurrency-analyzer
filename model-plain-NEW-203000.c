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
    if (!on)
    {
        pthread_create(&t->thread, NULL, valuing, o);
    }
    pthread_join(t->thread, NULL);
    if (on)
    {
        pthread_create(&t->thread, NULL, plain, o);
    }
}
static void f1(struct Task* t, struct Task* o, int on, int depth)
{
    (void)o;
    (void)on;
    (void)depth;
    f2(t, t, 0, 1);
    for (int i = 0; i < 2; ++i)
    {
        pthread_create(&t->thread, NULL, valuing, t);
    }
}
static void f0(struct Task* t, struct Task* o, int on, int depth)
{
    (void)o;
    (void)on;
    (void)depth;
    pthread_t mine;
    pthread_create(&mine, NULL, idle, NULL);
    pthread_create(&t->thread, NULL, rewriting, t);
    for (int i = 0; i < 1; ++i)
    {
        f2(t, o, 0, 0);
    }
    pthread_create(&t->thread, NULL, valuing, t);
    pthread_join(mine, NULL);
}
static struct Task A;
static struct Task B;
int main(void)
{
    int seen = 0;
    pthread_create(&A.spare, NULL, idle, NULL);
    pthread_create(&B.spare, NULL, idle, NULL);
    f0(&A, &A, 0, 1);
    f0(&B, &A, 0, 2);
    seen += shared;
    return seen;
}
