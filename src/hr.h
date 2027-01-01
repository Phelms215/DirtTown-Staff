// The site where one hires: who applies, who works, wages and training. It is a site in Economy's browser, so without Economy there is no crew.
#pragma once
#include "base/data.h"
#include <cstdint>

namespace hr {
void Join();                                                       // Economy is there: add the site
void Tick(uintptr_t site);                                         // wages, and people whose work ended
base::Data Save();
void Load(const base::Data& d);
int Hired();
std::string Name(uint32_t person);                                 // "Your worker": not one of the crew
bool Quick(uintptr_t site);                                        // the worker key and its list. true: its card is shown
}
