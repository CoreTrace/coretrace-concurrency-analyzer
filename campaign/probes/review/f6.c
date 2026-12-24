// Truth: 0/0 the slots of a structure, with the exclusive starts of a flag
#include <pthread.h>
#include <stddef.h>
#include <stdio.h>
static int first_total, second_total;
static void* one(void* unused) { (void)unused; first_total += 1; return NULL; }
static void* other(void* unused) { (void)unused; second_total += 1; return NULL; }
static void start_one(pthread_t* a, pthread_t* b, int left) { if (left) pthread_create(a, NULL, one, NULL); if (!left) pthread_create(b, NULL, other, NULL); }
static void run_all(int left) { pthread_t thread; start_one(&thread, &thread, left); pthread_join(thread, NULL); }
int main(int argc, char** argv) {
    (void)argv;
    run_all(argc > 1);
    printf("%d %d\n", first_total, second_total);
    return 0;
}
