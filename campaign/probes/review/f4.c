// Truth: 0/0 the same, started and joined in one helper
#include <pthread.h>
#include <stddef.h>
#include <stdio.h>
static int first_total, second_total;
static void* one(void* unused) { (void)unused; first_total += 1; return NULL; }
static void* other(void* unused) { (void)unused; second_total += 1; return NULL; }
static void start_two(pthread_t* a, pthread_t* b) { pthread_create(a, NULL, one, NULL); pthread_create(b, NULL, other, NULL); }
static void run_all(void) { pthread_t slots[2]; int first = 0; start_two(&slots[first], &slots[first + 1]); for (int i = 0; i < 2; ++i) pthread_join(slots[i], NULL); }
int main(void) {
    run_all();
    printf("%d %d\n", first_total, second_total);
    return 0;
}
