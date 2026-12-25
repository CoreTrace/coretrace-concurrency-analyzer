#include <pthread.h>
void wipe(pthread_t* list, int count) { for (int i = 0; i < count; ++i) list[i] = 0; }
