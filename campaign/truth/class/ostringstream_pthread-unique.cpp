// Truth: 0/0
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <map>
#include <memory>
#include <mutex>
#include <numeric>
#include <optional>
#include <pthread.h>
#include <queue>
#include <sstream>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>
void report();
static int shared;
class Worker
{
  public:
    void start() { pthread_create(&thread, nullptr, &Worker::entry, this); }
    void stop() { pthread_join(thread, nullptr); }
    static void* entry(void* self) { static_cast<Worker*>(self)->run(); return nullptr; }
    int total() const { return count + (int)text.size(); }
  private:
    void run()
    {
        std::ostringstream out; out << text << count; count = (int)out.str().size();
        shared += 1;
    }
    int count = 0;
    std::string text = "a";
    const char* name = "a";
    std::vector<int> values{1, 2, 3};
    std::map<std::string, int> seen;
    std::unordered_map<int, int> table;
    std::unique_ptr<int> owned;
    std::shared_ptr<int> common;
    std::optional<int> maybe;
    std::atomic<int> flag{0};
    std::mutex lock;
    std::function<int(int)> step;
    std::queue<int> jobs;
    pthread_t thread{};
};
int main()
{
    auto worker = std::make_unique<Worker>();
    worker->start();
    worker->stop();
    return shared + worker->total();
}
