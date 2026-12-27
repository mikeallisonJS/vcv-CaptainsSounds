#pragma once
#include <rack.hpp>

namespace captainssounds {
    struct BlankModule : rack::Module {
        BlankModule() { config(0, 0, 0); }
    };

    struct Blank901 : BlankModule {};
    struct Blank902 : BlankModule {};
    struct Blank904 : BlankModule {};
    struct Blank908 : BlankModule {};
}  // namespace captainssounds
