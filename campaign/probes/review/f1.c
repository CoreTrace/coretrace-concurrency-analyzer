// Truth: 0/0 two slots by constant index
#include <pthread.h>
#include <stddef.h>
#include <stdio.h>
static int first_total, second_total;
static void* one(void* unused) { (void)unused; first_total += 1; return NULL; }
static void* other(void* unused) { (void)unused; second_total += 1; return NULL; }
static void start_two(pthread_t* a, pthread_t* b) { pthread_create(a, NULL, one, NULL); pthread_create(b, NULL, other, NULL); }
int main(void) {
    pthread_t slots[2];
    start_two(&slots[0], &slots[1]);
    pthread_join(slots[0], NULL);
    pthread_join(slots[1], NULL);
    printf("%d %d\n", first_total, second_total);
    return 0;
}
