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
static struct worker* current;
int main(void)
{
    current = malloc(sizeof *current); if (current == NULL) return 1; current->number = 1;
    if (pthread_create(&current->thread, NULL, work, current) != 0) return 1;
    printf("working\n");
    pthread_join(current->thread, NULL);
    printf("%d\n", shared);
    return 0;
}
