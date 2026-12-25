// Truth: 0/0
#include <algorithm>
#include <any>
#include <array>
#include <atomic>
#include <barrier>
#include <bit>
#include <bitset>
#include <cctype>
#include <charconv>
#include <chrono>
#include <cmath>
#include <complex>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <exception>
#include <filesystem>
#include <format>
#include <forward_list>
#include <fstream>
#include <functional>
#include <future>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <latch>
#include <limits>
#include <list>
#include <locale>
#include <map>
#include <memory>
#include <mutex>
#include <numeric>
#include <optional>
#include <pthread.h>
#include <queue>
#include <random>
#include <ranges>
#include <regex>
#include <semaphore>
#include <set>
#include <shared_mutex>
#include <source_location>
#include <span>
#include <sstream>
#include <stack>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <tuple>
#include <typeinfo>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <valarray>
#include <variant>
#include <vector>
struct Task { int count = 0; pthread_t thread{}; };
Task task;
struct Item { int number = 0; std::string name; };
[[maybe_unused]] static std::ostream& operator<<(std::ostream& out, const Item& item) { return out << item.number << item.name; }
struct Key { int one; int two; bool operator<(const Key& key) const { return one < key.one || (one == key.one && two < key.two); } bool operator==(const Key&) const = default; };
struct KeyHash { std::size_t operator()(const Key& key) const { return static_cast<std::size_t>(key.one * 31 + key.two); } };
struct Before { bool operator()(const Key& one, const Key& two) const { return one.two < two.two; } };
struct Deleter { void operator()(Item* item) const { delete item; } };
struct Shape { virtual ~Shape() = default; virtual int area() const = 0; };
struct Square : Shape { int side = 2; int area() const override { return side * side; } };
struct Failure : std::runtime_error { using std::runtime_error::runtime_error; };
template <class... T> struct Overloaded : T... { using T::operator()...; };
template <class... T> Overloaded(T...) -> Overloaded<T...>;
static int shared, first, second;
static pthread_t spare;
static std::vector<int> numbers{1, 2, 3}, other{4, 5, 6};
static std::vector<std::string> names{"a", "b"};
static std::string text = "1";
static std::map<int, std::string> map;
static std::unordered_map<std::string, int> hashed;
static std::set<int> set;
static std::deque<int> deque{1};
static std::list<int> list{1};
static std::queue<int> queue;
static std::shared_ptr<Item> kept;
static std::istringstream input("x");
static std::mutex lock, second_lock;
static std::condition_variable ready;
static std::atomic<int> counter;
static std::atomic_flag flag;
static char buffer[32];
static void* idle(void* argument) { return argument; }
static void* writer(void*)
{
    { std::exception_ptr kept_error; try { throw 1; } catch (...) { kept_error = std::current_exception(); } try { if (kept_error) std::rethrow_exception(kept_error); } catch (int) { first = 1; } }
    task.count = 1;
    shared += 1;
    return nullptr;
}
int main()
{
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    pthread_join(spare, nullptr);
    return shared;
}
