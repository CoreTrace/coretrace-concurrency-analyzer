#include <pthread.h>
void fill(pthread_t* list, int count, pthread_t by) { for (int i = 0; i < count; ++i) list[i] = by; }
