// What of ours is kept for a map. Whose item pack is missing today is not looked for: its row stays in the file until the pack is back. So does what a newer version of ours wrote
#pragma once
#include "../base/rest.h"

namespace work {
inline const std::vector<base::RowKind> ROWS = {
    { "flag", "what", "", "what=delivery|gate|loading|tipping at", "" },
    { "truck", "", "*", "item at", "" },
    { "driver", "person", "*", "person item machine at pace loading tipping", "" },
    { "job", "person", "*", "kind=errand|grade|guest|trench person item machine at pace what to near place mod name kept group width stick x y z below side", "" } };
}
