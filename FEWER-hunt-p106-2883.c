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

int main(int a, char** argv) { (void)argv; int b = wide(); pthread_create(&other.spare, NULL, idle, NULL); int i = 0; int j = 0; int seen = 0; if (a < 127) return 0; for (; i != 1; i += 2) { while (j != b) { if (b == 1 && (unsigned char)a < 127) { seen += run(); if ((int)b == 1) continue; } else { j = 0; while (j < 1) { j += 1; if ((int)b == 1 || a < 127) continue; } if (input() < 1) continue; } if (input() < 2) goto L0; ++j; } if ((unsigned)a < 127) continue; } L0: ; (void)seen; return 0; }
