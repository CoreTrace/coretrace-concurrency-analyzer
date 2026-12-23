// Truth: 0/0 the helper joins the first thread before it starts the other into the same storage
#include <pthread.h>
#include <stddef.h>
#include <stdio.h>
static int first_total, second_total;
static void* one(void* unused) { (void)unused; first_total += 1; return NULL; }
static void* other(void* unused) { (void)unused; second_total += 1; return NULL; }
static void start_again(pthread_t* a, pthread_t* b, int again) { pthread_create(a, NULL, one, NULL); if (again) { pthread_join(*a, NULL); pthread_create(b, NULL, other, NULL); } }
static void run_all(int again) { pthread_t thread; start_again(&thread, &thread, again); pthread_join(thread, NULL); }
int main(int argc, char** argv) {
    (void)argv;
    run_all(argc > 1);
    printf("%d %d\n", first_total, second_total);
    return 0;
}
