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
static struct worker first, second;
int main(void)
{
    first.next = &second; second.number = 1;
    if (pthread_create(&first.next->thread, NULL, work, first.next) != 0) return 1;
    printf("working\n");
    pthread_join(first.next->thread, NULL);
    printf("%d\n", shared);
    return 0;
}
