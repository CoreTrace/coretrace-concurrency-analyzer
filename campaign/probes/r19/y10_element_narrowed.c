// As y08 through a conversion. Truth: 1 race.
#include <pthread.h>
#include <stddef.h>
static int data[512];
static void touch(int index) { data[(unsigned char)index] += 1; }
static void* first(void* a) { (void)a; touch(0); return NULL; }
static void* second(void* a) { (void)a; touch(256); return NULL; }
int main(void)
{
    pthread_t one, two;
    pthread_create(&one, NULL, first, NULL);
    pthread_create(&two, NULL, second, NULL);
    pthread_join(one, NULL);
    pthread_join(two, NULL);
    return data[0];
}
