// Truth: 0/0 two slots by an index kept in a variable
#include <pthread.h>
#include <stddef.h>
#include <stdio.h>
static int first_total, second_total;
static void* one(void* unused) { (void)unused; first_total += 1; return NULL; }
static void* other(void* unused) { (void)unused; second_total += 1; return NULL; }
static void start_two(pthread_t* a, pthread_t* b) { pthread_create(a, NULL, one, NULL); pthread_create(b, NULL, other, NULL); }
int main(void) {
    pthread_t slots[2];
    int first = 0;
    start_two(&slots[first], &slots[first + 1]);
    for (int i = 0; i < 2; ++i)
        pthread_join(slots[i], NULL);
    printf("%d %d\n", first_total, second_total);
    return 0;
}
