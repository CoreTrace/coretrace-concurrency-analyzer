#include <algorithm>
#include <pthread.h>
#include <vector>
struct Task { int count; pthread_t thread; };
extern Task task;
extern pthread_t spare;
static std::vector<int> values{1, 2, 3};
void refresh() { values.push_back(1); }
