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

int main(int a, char** argv) { (void)argv; int b = wide(); pthread_create(&other.spare, NULL, idle, NULL); int i = 0; int j = 0; int k = 0; int l = 0; int seen = 0; int n0 = (int)(a + 255); union { int all; unsigned char low; unsigned short half; } n1; n1.all = b + 255; short n2 = (short)((int)a); if (a <= 1) { for (; i < 1; i += 2) { for (; k < 0; k = k + 1) { if (a <= 1) goto L0; } } if ((int)(signed char)a <= 1) { j = 2; if ((int)(int)a <= 1) goto L1; } else { for (; k <= 1; k = k + 1) { for (l = 0; l <= 2; ++l) { seen += input(); run(); } while (i < 3) { seen += input(); seen += input(); ++i; } i = 0; do { if (n0 <= 0) continue; } while (++i <= 1); } } } i = 0; while ((signed char)n0 <= 0 && i != 2) { seen += input(); for (; j != 1; j += 1) { do { if ((signed char)(int)n0 <= 0 && (long)a <= 1) break; } while (++l < 2); if ((unsigned)a <= 1 && (short)a <= 1) break; } i++; } input(); L0: ; L1: ; (void)seen; return 0; }
