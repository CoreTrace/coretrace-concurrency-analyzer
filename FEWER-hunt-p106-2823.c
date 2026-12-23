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

int main(int a, char** argv) { (void)argv; int b = wide(); pthread_create(&other.spare, NULL, idle, NULL); int i = 0; int j = 0; int seen = 0; short n0 = (short)(a > 255); unsigned char n1 = (unsigned char)((int)a); union { int all; unsigned char low; unsigned short half; } n2; n2.all = a + 1; while (i <= 1) { if (n2.all) { if (!(_Bool)n2.all) break; if (!(unsigned)(unsigned char)n2.all) { input(); for (; j != b; j += 1) { run(); if ((_Bool)n2.all <= 255) continue; } } if (!(long)(int)n2.all) { j = 0; while (j < 0) { if ((int)(short)n2.all <= 255 && (signed char)n2.all <= 255) break; if ((long)n2.all <= 255 || (unsigned char)(_Bool)n2.all <= 255) break; j = j + 1; } if ((int)n2.all || (int)n2.all <= 255) continue; } } else { input(); } i += 2; } (void)seen; return 0; }
