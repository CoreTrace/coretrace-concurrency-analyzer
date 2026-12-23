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

int main(int a, char** argv) { (void)argv; int b = wide(); pthread_create(&other.spare, NULL, idle, NULL); int i = 0; int j = 0; int k = 1; int l = 0; int seen = 0; _Bool n0 = (_Bool)((short)a); unsigned char n1 = (unsigned char)(b); j = 0; do { if (a != 0 || (unsigned char)(signed char)a != 0) { if ((short)a != 0) { if ((int)a || (int)(int)a != 0) continue; break; } seen += run(); if ((long)a != 0) continue; } else { do { if (a != 0 || (unsigned)a != 0) break; for (; i != 1; i = i + 1) { if (a != 0) continue; seen += input(); } } while (++k < 0); switch ((int)b) { case 0: if (a != 0 && (unsigned char)(signed char)a) { i = 0; input(); } else { if (!(int)(long)a || !a) break; }  case 1: if (!(unsigned)a) break;  default: for (; l <= 1; l += 2) { if ((short)a) { if (!(long)(signed char)a && (_Bool)(int)a != 0) continue; break; } if (a != 0 && a != 0) { if ((_Bool)a != 0 || (int)a != 0) continue; break; } } } } if ((int)a != 0) { for (l = 0; l < 2; l = l + 1) { if ((short)(int)a != 0 || (short)a != 0) continue; if (a != 0) break; } if (a != 0) break; } j = j + 1; } while (j <= 0); (void)seen; return 0; }
