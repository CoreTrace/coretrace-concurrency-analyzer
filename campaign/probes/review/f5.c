// Truth: 0/0 two members of one structure
#include <pthread.h>
#include <stddef.h>
#include <stdio.h>
static int first_total, second_total;
static void* one(void* unused) { (void)unused; first_total += 1; return NULL; }
static void* other(void* unused) { (void)unused; second_total += 1; return NULL; }
struct Pair { pthread_t left, right; };
static void start_two(pthread_t* a, pthread_t* b) { pthread_create(a, NULL, one, NULL); pthread_create(b, NULL, other, NULL); }
static void run_all(void) { struct Pair pair; start_two(&pair.left, &pair.right); pthread_join(pair.left, NULL); pthread_join(pair.right, NULL); }
int main(void) {
    run_all();
    printf("%d %d\n", first_total, second_total);
    return 0;
}
