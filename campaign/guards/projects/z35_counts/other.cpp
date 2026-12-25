#include <exception>
#include <pthread.h>
struct Task { int count = 0; pthread_t thread{}; };
extern Task task; extern pthread_t spare;
struct Bad : std::exception { const char* what() const noexcept override { task.count = 1; return ""; } };
void go() { try { throw Bad(); } catch (const std::exception& e) { e.what(); } }
