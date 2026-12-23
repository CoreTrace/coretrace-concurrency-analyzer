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

int main(int a, char** argv) { (void)argv; int b = wide(); pthread_create(&other.spare, NULL, idle, NULL); int i = 1; int j = 1; int seen = 0; int n0 = (int)(a + 127); L0: ; input(); for (i = 0; i < 2; i = i + 1) { if (b >= 2) { if ((short)b >= 2) continue; for (; j <= b; j++) { for (j = 0; j < 3; ++j) { if ((signed char)b >= 2 || (_Bool)b >= 2) continue; run(); } if ((signed char)b >= 2) break; } } else { if ((int)b >= 2) continue; for (; j < 0; j = j + 1) { j = 0; while (j < 2) { j += 2; if (input() < 1) break; if (b >= 2) continue; if ((short)(int)b) break; } } } if ((int)b >= 2) continue; L1: ; } (void)seen; return 0; }
