// Standalone policy check for character creation during shutdown.
#include "../runtime/policy/infra/CharacterCreationPolicy.h"

#include <string_view>

int main()
{
    using namespace TortoiseBots::creation;
    using namespace std::chrono_literals;

    static_assert(Refusal(false) == nullptr);
    static_assert(std::string_view(Refusal(true)) == "the server is stopping");

    constexpr Clock::time_point start(12s);
    constexpr auto deadline = SaveDeadline(start);
    static_assert(deadline == start + 5s);
    static_assert(MayWaitForSave(start, deadline));
    static_assert(MayWaitForSave(start + 4999ms, deadline));
    static_assert(!MayWaitForSave(start + 5s, deadline));
    static_assert(!MayWaitForSave(start + 6s, deadline));
}
