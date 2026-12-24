// Truth: 0/0 the slots of a global array, started and joined by helpers
#include <pthread.h>
#include <stddef.h>
#include <stdio.h>
static int first_total, second_total;
static void* one(void* unused) { (void)unused; first_total += 1; return NULL; }
static void* other(void* unused) { (void)unused; second_total += 1; return NULL; }
static pthread_t slots[2];
static void start_two(pthread_t* a, pthread_t* b) { pthread_create(a, NULL, one, NULL); pthread_create(b, NULL, other, NULL); }
static void start_all(void) { for (int i = 0; i < 2; i += 2) start_two(&slots[i], &slots[i + 1]); }
static void join_all(void) { for (int i = 0; i < 2; ++i) pthread_join(slots[i], NULL); }
int main(void) {
    start_all();
    join_all();
    printf("%d %d\n", first_total, second_total);
    return 0;
}
