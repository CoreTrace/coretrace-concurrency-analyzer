// SPDX-License-Identifier: Apache-2.0
// Unit of main: it hands its copy of work one object for both parameters, so the join in work
// waits for the spare while the thread runs on. The other unit uses its own copy of work, on two
// objects (#241).
#include "entries.hpp"

int shared;

void run_helper();

int main()
{
    Task task = {};
    pthread_create(&task.spare, nullptr, idle, nullptr);
    int seen = work(&task, &task, rewriting);
    pthread_join(task.spare, nullptr);
    run_helper();
    return seen;
}
