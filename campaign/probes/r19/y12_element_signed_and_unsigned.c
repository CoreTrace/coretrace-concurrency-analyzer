// 200 read as a signed byte is -56: middle[-56] is data[200], as the other thread's index. 
// Truth: 1 race.
#include <pthread.h>
#include <stddef.h>
static int data[512];
static void below(signed char index) { (&data[256])[index] += 1; }
static void above(unsigned char index) { data[index] += 1; }
static void* first(void* a) { (void)a; below((signed char)200); return NULL; }
static void* second(void* a) { (void)a; above(200); return NULL; }
int main(void)
{
    pthread_t one, two;
    pthread_create(&one, NULL, first, NULL);
    pthread_create(&two, NULL, second, NULL);
    pthread_join(one, NULL);
    pthread_join(two, NULL);
    return data[0];
}
