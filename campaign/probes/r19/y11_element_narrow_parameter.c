// The parameter itself is narrow: 256 is passed as 0. Truth: 1 race.
#include <pthread.h>
#include <stddef.h>
static int data[512];
static void touch(unsigned char index) { data[index] += 1; }
static void* first(void* a) { (void)a; touch(0); return NULL; }
static void* second(void* a) { (void)a; touch((unsigned char)256); return NULL; }
int main(void)
{
    pthread_t one, two;
    pthread_create(&one, NULL, first, NULL);
    pthread_create(&two, NULL, second, NULL);
    pthread_join(one, NULL);
    pthread_join(two, NULL);
    return data[0];
}
