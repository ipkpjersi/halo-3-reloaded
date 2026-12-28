// As on the standalone Linux build, fail the link on unresolved symbols.
#include "../../sdk/runtime/port_runtime.h"

const port_poisoned_datum port_poison_table[1] = { { 0, 0, 0 } };
const __SIZE_TYPE__ port_poison_count = 0;
