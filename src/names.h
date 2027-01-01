// The names over the heads of the workers on foot: only near by, and only while they are wanted
#pragma once
#include <cstdint>
namespace names {
bool Shown();
void Show(bool on);                                                // kept in the mod's settings
void Frame(uintptr_t site);                                        // once for each picture, in the loader's frame
}
