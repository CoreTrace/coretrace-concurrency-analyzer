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

int main(void)
{
    struct worker* w = malloc(sizeof *w); if (w == NULL) return 1; w->number = 1;
    if (pthread_create(&w->thread, NULL, work, w) != 0) return 1;
    printf("working\n");
    pthread_join(w->thread, NULL);
    printf("%d\n", shared);
    return 0;
}
