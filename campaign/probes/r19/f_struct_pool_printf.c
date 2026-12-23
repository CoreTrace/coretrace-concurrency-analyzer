// Truth: no race, no missing join.
#include <pthread.h>
#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>
struct worker { pthread_t thread; int number; struct worker* next; };
static int shared;
void log_it(const char* text);
int compute(int value);
static void* work(void* argument) { struct worker* self = argument; shared += self->number; return NULL; }
static struct pool { struct worker* current; int size; } pool; static struct worker first;
int main(void)
{
    pool.current = &first; pool.current->number = 1;
    if (pthread_create(&pool.current->thread, NULL, work, pool.current) != 0) return 1;
    printf("working\n");
    pthread_join(pool.current->thread, NULL);
    printf("%d\n", shared);
    return 0;
}
