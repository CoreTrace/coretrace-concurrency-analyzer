// SPDX-License-Identifier: Apache-2.0
// This unit points redirect at main's control block, whose address it keeps there (#241).
#include "ctl.h"

struct Ctl* redirect = &control;
