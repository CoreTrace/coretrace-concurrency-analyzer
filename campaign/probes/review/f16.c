// Truth: 0/0 a recursion that starts into either of two places, called with one, joined each time
#include <pthread.h>
#include <stddef.h>
#include <stdio.h>
static int first_total, second_total;
static void* one(void* unused) { (void)unused; first_total += 1; return NULL; }
static void* other(void* unused) { (void)unused; second_total += 1; return NULL; }
static void start_one(pthread_t* a, pthread_t* b, int depth) { if (depth > 0) { start_one(b, a, depth - 1); return; } pthread_create(a, NULL, one, NULL); }
static void run_all(void) { pthread_t thread; start_one(&thread, &thread, 3); pthread_join(thread, NULL); }
int main(void) {
    pthread_t beside;
    run_all();
    pthread_create(&beside, NULL, other, NULL);
    pthread_join(beside, NULL);
    printf("%d %d\n", first_total, second_total);
    return 0;
}
