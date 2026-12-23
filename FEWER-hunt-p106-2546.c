#include <pthread.h>
#include <stddef.h>
#include <stdio.h>
struct Task { pthread_t thread; pthread_t spare; struct Task* self; };
static int shared; static struct Task task; static struct Task other;
static int input(void) { return getchar() & 3; }
static int wide(void) { return (getchar() << 8) | getchar(); }
static void* idle(void* argument) { (void)argument; return NULL; }
static void* writer(void* argument) { struct Task* held = argument; held->thread = held->spare; shared += 1; return NULL; }
static int run(void)
{
    struct Task* previous = task.self;
    task.self = &task;
    if (previous != NULL)
        previous->self = &other;
    pthread_create(&task.self->thread, NULL, writer, &other);
    pthread_join(task.self->thread, NULL);
    return shared;
}

int main(int a, char** argv) { (void)argv; int b = wide(); pthread_create(&other.spare, NULL, idle, NULL); int i = 0; int j = 1; int seen = 0; seen += input(); if (b != 1) { for (; i < 3; ++i) { if ((int)b != 1) break; } i = 0; while (i < 2) { if ((int)(unsigned char)b != 1 && b != 1) break; for (; j != 2; j = j + 1) { for (; j != 0; j = j + 1) { seen += run(); if ((short)(_Bool)b != 1) continue; if (b != 1) continue; } switch ((int)b) { case 0: if ((signed char)b != 1) continue;  case 1: if ((int)b != 1) goto L0;  default: i = 0; } } ++i; } if (!(signed char)b || b != 1) return 0; } L0: ; (void)seen; return 0; }
