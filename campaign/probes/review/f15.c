// Truth: 1/1 another thread started and joined beside does not wait for the displaced one
#include <pthread.h>
#include <stddef.h>
#include <stdio.h>
static int first_total, second_total;
static void* one(void* unused) { (void)unused; first_total += 1; return NULL; }
static void* other(void* unused) { (void)unused; second_total += 1; return NULL; }
static int third_total;
static void* third(void* unused) { (void)unused; third_total += 1; return NULL; }
static void start_two(pthread_t* a, pthread_t* b) { pthread_create(a, NULL, one, NULL); pthread_create(b, NULL, other, NULL); }
static void start_third(pthread_t* a) { pthread_create(a, NULL, third, NULL); }
static void run_all(void) { pthread_t thread, beside; start_two(&thread, &thread); start_third(&beside); pthread_join(beside, NULL); pthread_join(thread, NULL); }
int main(void) {
    run_all();
    printf("%d %d %d\n", first_total, second_total, third_total);
    return 0;
}
