#pragma once

#include "exostring.h"
#include <cstring>

inline bool K1IsSandboxModule(const CExoString& name)
{
    return name == "k1sbdune" || std::strncmp(name.CStr(), "k1sb_", 5) == 0;
}
