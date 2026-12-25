// Truth: 1/1 the helper hands both places on to one that starts into each
#include <pthread.h>
#include <stddef.h>
#include <stdio.h>
static int first_total, second_total;
static void* one(void* unused) { (void)unused; first_total += 1; return NULL; }
static void* other(void* unused) { (void)unused; second_total += 1; return NULL; }
static void start_two(pthread_t* a, pthread_t* b) { pthread_create(a, NULL, one, NULL); pthread_create(b, NULL, other, NULL); }
static void hand_on(pthread_t* a, pthread_t* b) { start_two(a, b); }
static void run_all(void) { pthread_t thread; hand_on(&thread, &thread); pthread_join(thread, NULL); }
int main(void) {
    run_all();
    printf("%d %d\n", first_total, second_total);
    return 0;
}
