#pragma once
#include <string>

namespace TortoiseBots
{
namespace h3
{
class Rec
{
public:
    explicit Rec(char const* = "") {}
    Rec& S(char const*, std::string const&) { return *this; }
    Rec& S(char const*, char const*) { return *this; }
};
}
}
