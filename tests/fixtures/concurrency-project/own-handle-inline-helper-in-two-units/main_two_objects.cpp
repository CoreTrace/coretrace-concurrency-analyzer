// SPDX-License-Identifier: Apache-2.0
// Unit of main: it hands its copy of work two objects, as the other unit does with its own copy
// (#241).
#include "entries.hpp"

int shared;

void run_helper();

int main()
{
    Task task = {};
    Task other = {};
    pthread_create(&task.spare, nullptr, idle, nullptr);
    int seen = work(&task, &other, rewriting);
    pthread_join(task.spare, nullptr);
    run_helper();
    return seen;
}
