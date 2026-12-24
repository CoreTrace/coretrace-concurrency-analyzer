// Truth: 1
#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
struct Task { int count; pthread_t thread; };
static struct Task task;
static int shared;
static int ready;
static pthread_t spare;
static void* idle(void* a) { return a; }
static void set(void) { task.thread = spare; }
static void d0(void (*f)(void)) { f(); }
static void d1(void (*f)(void)) { d0(f); }
static void d2(void (*f)(void)) { d1(f); }
static void d3(void (*f)(void)) { d2(f); }
static void d4(void (*f)(void)) { d3(f); }
static void d5(void (*f)(void)) { d4(f); }
static void d6(void (*f)(void)) { d5(f); }
static void d7(void (*f)(void)) { d6(f); }
static void d8(void (*f)(void)) { d7(f); }
static void d9(void (*f)(void)) { d8(f); }
static void d10(void (*f)(void)) { d9(f); }
static void d11(void (*f)(void)) { d10(f); }
static void* writer(void* argument) { struct Task* mine = argument; (void)mine; d11(set); shared += 1; return argument; }
int main(int argc, char** argv) { ready = argc; (void)argv; pthread_create(&spare, 0, idle, 0); pthread_create(&task.thread, 0, writer, &task); pthread_join(task.thread, 0); return shared; }
