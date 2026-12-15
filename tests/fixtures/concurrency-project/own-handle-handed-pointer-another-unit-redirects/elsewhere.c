// SPDX-License-Identifier: Apache-2.0
// This unit points redirect at a control block of its own, and names main's nowhere (#241).
#include "ctl.h"

static struct Ctl spot;
struct Ctl* redirect = &spot;
