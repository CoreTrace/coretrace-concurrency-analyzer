// SPDX-License-Identifier: Apache-2.0
// step writes the elements of the array it is handed, wherever its index picks them (#241, #267).
void step(int* rounds)
{
    for (int i = 0; i < 1; ++i)
        rounds[i] += 1;
}
