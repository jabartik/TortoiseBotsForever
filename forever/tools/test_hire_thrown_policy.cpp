#include "../../runtime/policy/fieldkit/HireThrownPolicy.h"

#include <cassert>
#include <initializer_list>
#include <iostream>

int main()
{
    using namespace TortoiseBots::fieldkit;
    using Action = HireThrownAction;
    enum class Result { Ok, ClientLockedOut, GenericStunned, NotInCombat, ItemCooldown, WrongSlot };
    struct RefusalCase
    {
        Result result;
        bool lasting;
    };
    RefusalCase const refusalCases[] = {
        {Result::Ok, false},
        {Result::ClientLockedOut, false},
        {Result::GenericStunned, false},
        {Result::NotInCombat, false},
        {Result::ItemCooldown, false},
        {Result::WrongSlot, true},
    };
    for (RefusalCase const& test : refusalCases)
        assert(IsLastingThrownRefusal(test.result, Result::Ok, Result::ClientLockedOut, Result::GenericStunned,
            Result::NotInCombat, Result::ItemCooldown) == test.lasting);
    assert(!ThrownRefusalLimitExceeded(4096));
    assert(ThrownRefusalLimitExceeded(4097));

    ThrownEquipFacts const refusal{10, 25};

    struct Case
    {
        bool rangedEmpty;
        std::initializer_list<bool> usable;
        ThrownEquipFacts current;
        ThrownEquipFacts const* remembered;
        Action action;
        std::size_t baggedIndex = 0;
    };
    Case const cases[] = {
        {true, {false, true, true}, {10, 25}, nullptr, Action::EquipBagged, 1},
        {true, {false, false}, {10, 25}, nullptr, Action::GiveStarter},
        {true, {}, {10, 25}, nullptr, Action::GiveStarter},
        {false, {true}, {10, 25}, nullptr, Action::None},
        {false, {}, {10, 25}, &refusal, Action::GiveStarter},
        {true, {false}, {10, 25}, &refusal, Action::None},
        {true, {true}, {10, 25}, &refusal, Action::EquipBagged},
        {true, {false}, {11, 25}, &refusal, Action::GiveStarter},
        {true, {false}, {10, 26}, &refusal, Action::GiveStarter},
    };
    for (Case const& test : cases)
    {
        std::size_t checked = 0;
        auto const choice = ChooseHireThrown(test.rangedEmpty, test.usable.size(), [&](std::size_t index)
        {
            ++checked;
            return test.usable.begin()[index];
        }, StarterThrownRefused(test.current, test.remembered));
        assert(choice.action == test.action);
        if (test.action == Action::EquipBagged)
        {
            assert(choice.baggedIndex == test.baggedIndex);
            assert(checked == test.baggedIndex + 1);
        }
        if (!test.rangedEmpty)
            assert(checked == 0);
    }
    std::cout << "PASS: test_hire_thrown_policy\n";
    return 0;
}
