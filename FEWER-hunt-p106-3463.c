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

int main(int a, char** argv) { (void)argv; int b = wide(); pthread_create(&other.spare, NULL, idle, NULL); int i = 1; int j = 0; int seen = 0; int n0 = (int)(b > 1); unsigned n1 = (unsigned)(a + 255); short n2 = (short)(a); if ((int)n1 < 127) { i = 0; while (i < n1) { for (; j < n0; ++j) { for (;;) { if (j >= 2) break; if ((short)(unsigned char)n1 < 127) continue; run(); if ((_Bool)n1 < 127) continue; j += 1; } } ++i; } for (; i != 2; i++) { if ((_Bool)n1 < 127) { if ((int)n1 != 127) continue; break; } if ((long)(int)n1 != 127 || !(unsigned)n1) continue; } i = 0; } (void)seen; return 0; }
