// Truth: 0
#include <algorithm>
#include <iostream>
#include <map>
#include <memory>
#include <numeric>
#include <optional>
#include <pthread.h>
#include <sstream>
#include <string>
#include <utility>
#include <vector>
static std::string text = "a";
static const char* name = "a";
static std::vector<int> values{1, 2};
static std::map<std::string, int> seen{{"a", 1}};
static std::pair<int, int> both{1, 2};
static int total[2];
static void* first(void* argument)
{
    total[0] = std::accumulate(values.cbegin(), values.cend(), 0);
    return argument;
}
static void* second(void* argument)
{
    total[1] = std::accumulate(values.cbegin(), values.cend(), 0);
    return argument;
}
int main()
{
    pthread_t one, two;
    pthread_create(&one, nullptr, first, nullptr);
    pthread_create(&two, nullptr, second, nullptr);
    pthread_join(one, nullptr);
    pthread_join(two, nullptr);
    return total[0] + total[1];
}
