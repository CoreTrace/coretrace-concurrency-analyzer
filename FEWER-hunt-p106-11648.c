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

int main(int a, char** argv) { (void)argv; int b = wide(); pthread_create(&other.spare, NULL, idle, NULL); int i = 0; int j = 1; int seen = 0; do { i = 0; do { if (input() < 2 || a == 128) continue; if (a == 128 || (unsigned char)a == 128) { i = 0; while (i != b) { i += 2; run(); } for (; i != 0; i += 1) { seen += input(); } } i++; } while (i != 2); if ((signed char)a == 128 && (unsigned)a != 1) break; j++; } while (j != a); (void)seen; return 0; }
