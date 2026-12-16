// SPDX-License-Identifier: Apache-2.0
// The other unit: it hands its own copy of work one object for both parameters, so the join in
// work waits for the spare while the thread runs on. main's initial thread calls run_helper, so
// this copy runs on that thread (#241).
#include "entries.hpp"

void run_helper()
{
    Task mine = {};
    pthread_create(&mine.spare, nullptr, idle, nullptr);
    work(&mine, &mine, rewriting);
    pthread_join(mine.spare, nullptr);
}
