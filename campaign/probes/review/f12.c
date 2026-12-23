// Truth: 0/0 the first identifier is copied, and joined through the copy
#include <pthread.h>
#include <stddef.h>
#include <stdio.h>
static int first_total, second_total;
static void* one(void* unused) { (void)unused; first_total += 1; return NULL; }
static void* other(void* unused) { (void)unused; second_total += 1; return NULL; }
static void start_two(pthread_t* a, pthread_t* b, pthread_t* kept) { pthread_create(a, NULL, one, NULL); *kept = *a; pthread_create(b, NULL, other, NULL); }
static void run_all(void) { pthread_t thread, kept; start_two(&thread, &thread, &kept); pthread_join(kept, NULL); pthread_join(thread, NULL); }
int main(void) {
    run_all();
    printf("%d %d\n", first_total, second_total);
    return 0;
}
