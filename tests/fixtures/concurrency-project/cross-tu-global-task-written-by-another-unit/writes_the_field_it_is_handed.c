// SPDX-License-Identifier: Apache-2.0
// step writes the field it is handed, and nothing around it (#241, #267).
void step(int* count)
{
    *count += 1;
}
