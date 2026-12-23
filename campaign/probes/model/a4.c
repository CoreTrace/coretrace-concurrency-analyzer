#include <pthread.h>
#include <stddef.h>
struct Task { int value; pthread_t thread; pthread_t spare; struct Task* self; };
static int shared;
static void* idle(void* argument) { (void)argument; return NULL; }
static void* plain(void* argument) { (void)argument; shared += 1; return NULL; }
static void* rewriting(void* argument) { struct Task* task = argument; task->thread = task->spare; shared += 1; return NULL; }
static void* through_self(void* argument) { struct Task* task = argument; task->self->thread = task->spare; shared += 1; return NULL; }
static void f1(struct Task* t) { pthread_create(&t->thread, NULL, through_self, t); }
int main(void)
{
    struct Task A = {0}; struct Task B = {0}; int seen = 0;
    A.self = &B; B.self = &A;
    pthread_create(&A.spare, NULL, idle, NULL); pthread_create(&B.spare, NULL, idle, NULL);
    pthread_create(&A.thread, NULL, rewriting, &B);
    pthread_join(A.thread, NULL);
    f1(&A);
    pthread_join(A.thread, NULL);
    seen += shared;
    return seen;
}
