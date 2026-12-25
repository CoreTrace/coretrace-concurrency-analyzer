#include <pthread.h>
struct Task { int count; pthread_t thread; };
extern struct Task task;
extern pthread_t* view;
void aim(void) { static pthread_t own; view = &own; }
