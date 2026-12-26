// Standalone test of the core-free say-row rules: forever/src/host/TbBotSayPure.h.
//
//   g++ -std=c++17 -O1 -Wall -Wextra -I. -Iforever/src forever/tools/test_bot_say_pure.cpp -o /tmp/test_bot_say_pure && /tmp/test_bot_say_pure

#include "host/TbBotSayPure.h"

#include <cstdint>
#include <cstdio>
#include <string_view>

namespace pure = TortoiseBots::botsay::pure;

static int g_checks = 0;
static int g_fail = 0;

#define CHECK(cond) do { ++g_checks; if (!(cond)) { ++g_fail; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

// A say row is found by the qualifier the strategy's NextAction carries; a qualifier no row owns says nothing.
static void QualifiersMapToRows()
{
    pure::KindLines const* critical = pure::FindKind("critical health");
    CHECK(critical != nullptr);
    CHECK(critical && critical->kind == pure::SayKind::CriticalHealth);
    pure::KindLines const* lowHealth = pure::FindKind("low health");
    CHECK(lowHealth != nullptr);
    CHECK(lowHealth && lowHealth->kind == pure::SayKind::LowHealth);
    pure::KindLines const* lowMana = pure::FindKind("low mana");
    CHECK(lowMana != nullptr);
    CHECK(lowMana && lowMana->kind == pure::SayKind::LowMana);
    pure::KindLines const* aoe = pure::FindKind("aoe");
    CHECK(aoe != nullptr);
    CHECK(aoe && aoe->kind == pure::SayKind::Aoe);
    pure::KindLines const* lowAmmo = pure::FindKind("low ammo");
    CHECK(lowAmmo != nullptr);
    CHECK(lowAmmo && lowAmmo->kind == pure::SayKind::LowAmmo);
    pure::KindLines const* noAmmo = pure::FindKind("no ammo");
    CHECK(noAmmo != nullptr);
    CHECK(noAmmo && noAmmo->kind == pure::SayKind::NoAmmo);
    CHECK(pure::FindKind("") == nullptr);
    CHECK(pure::FindKind("suggest what to do") == nullptr);
}

// Every row has three catalog keys; a pick wraps instead of reading past the row, so a caller's random number can be
// any value.
static void PicksWrapInsideTheRow()
{
    pure::KindLines const* critical = pure::FindKind("critical health");
    CHECK(critical && critical->count == 3);
    if (!critical)
        return;
    CHECK(std::string_view(pure::PickLine(*critical, 0)) == "tb_say_critical_health_1");
    CHECK(std::string_view(pure::PickLine(*critical, 1)) == "tb_say_critical_health_2");
    CHECK(std::string_view(pure::PickLine(*critical, 2)) == "tb_say_critical_health_3");
    CHECK(std::string_view(pure::PickLine(*critical, 3)) == "tb_say_critical_health_1");
    CHECK(std::string_view(pure::PickLine(*critical, 5)) == "tb_say_critical_health_3");

    CHECK(std::string_view(pure::PickLine(*pure::FindKind("no ammo"), 0)) == "tb_say_no_ammo_1");
}

static void AmmoWordsMatchTheWeapon()
{
    struct Row { std::uint32_t weapon; char const* word; };
    Row const rows[] = {
        {ai::kRangedSubGun, "bullets"},
        {ai::kRangedSubBow, "arrows"},
        {ai::kRangedSubCrossbow, "arrows"},
        {ai::kRangedSubThrown, nullptr},
        {ai::kRangedSubNone, nullptr},
    };
    for (Row const& row : rows)
    {
        char const* word = pure::AmmoWord(row.weapon);
        if (row.word)
            CHECK(word && std::string_view(word) == row.word);
        else
            CHECK(!word);
    }
    CHECK(pure::IsAmmoCall(pure::SayKind::LowAmmo));
    CHECK(pure::IsAmmoCall(pure::SayKind::NoAmmo));
    CHECK(!pure::IsAmmoCall(pure::SayKind::LowMana));
}

// The value stores when the bot last said any line; a bot says another line (for the same or a different condition)
// only after the repeat window. The default "never said" stamp is old enough to pass at once.
static void RepeatWindowIsThirtySeconds()
{
    CHECK(pure::MaySay(-120, 0));
    CHECK(pure::MaySay(0, 29) == false);
    CHECK(pure::MaySay(0, 30));
    CHECK(pure::MaySay(0, 31));
    CHECK(pure::MaySay(10, 39) == false);
    CHECK(pure::MaySay(10, 40));
    CHECK(pure::kRepeatSeconds == 30);

    // Two distinct conditions on the same bot share one stamp: critical health at t=100 blocks low mana until t=130.
    std::int64_t botLastSaid = -120;
    CHECK(pure::MaySay(botLastSaid, 100));
    botLastSaid = 100;
    CHECK(pure::MaySay(botLastSaid, 105) == false);
    CHECK(pure::MaySay(botLastSaid, 129) == false);
    CHECK(pure::MaySay(botLastSaid, 130));
}

static void AmmoWarningsFollowTheRemainingRounds()
{
    using Kind = pure::SayKind;
    using Step = pure::AmmoWarning;
    pure::AmmoWarningState state;
    struct Row { std::uint32_t rounds; Kind kind; Step expected; };
    Row const rows[] = {
        {120, Kind::LowAmmo, Step::None},
        {99, Kind::LowAmmo, Step::Low},
        {80, Kind::LowAmmo, Step::None},
        {31, Kind::LowAmmo, Step::None},
        {30, Kind::LowAmmo, Step::None},
        {29, Kind::LowAmmo, Step::VeryLow},
        {10, Kind::LowAmmo, Step::None},
        {0, Kind::LowAmmo, Step::None},
        {0, Kind::NoAmmo, Step::Empty},
        {0, Kind::NoAmmo, Step::None},
        {100, Kind::LowAmmo, Step::None},
        {99, Kind::LowAmmo, Step::Low},
        {0, Kind::NoAmmo, Step::Empty},
    };
    for (Row const& row : rows)
    {
        pure::ObserveAmmo(state, ai::kRangedSubBow, row.rounds);
        Step const step = pure::PendingAmmoWarning(state, row.kind, row.rounds, true);
        CHECK(step == row.expected);
        pure::MarkAmmoWarningSaid(state, step);
    }
}

static void EmptyAmmoWarningRequiresAGroup()
{
    using Kind = pure::SayKind;
    using Step = pure::AmmoWarning;
    pure::AmmoWarningState state;
    pure::ObserveAmmo(state, ai::kRangedSubBow, 0);
    CHECK(pure::PendingAmmoWarning(state, Kind::NoAmmo, 0, false) == Step::None);
    CHECK(pure::PendingAmmoWarning(state, Kind::NoAmmo, 0, true) == Step::Empty);
}

static void AmmoWarningsSurviveBlockedSpeechAndResetForNewAmmo()
{
    using Kind = pure::SayKind;
    using Step = pure::AmmoWarning;
    pure::AmmoWarningState state;
    pure::ObserveAmmo(state, ai::kRangedSubBow, 120);
    pure::ObserveAmmo(state, ai::kRangedSubBow, 20);
    CHECK(pure::PendingAmmoWarning(state, Kind::LowAmmo, 20, true) == Step::VeryLow);
    for (std::int64_t now = 128; now <= 130; ++now)
    {
        Step const step = pure::PendingAmmoWarning(state, Kind::LowAmmo, 20, true);
        CHECK(step == Step::VeryLow);
        if (pure::MaySay(100, now))
            pure::MarkAmmoWarningSaid(state, step);
    }
    CHECK(pure::PendingAmmoWarning(state, Kind::LowAmmo, 20, true) == Step::None);
    CHECK(pure::PendingAmmoWarning(state, Kind::LowAmmo, 50, true) == Step::None);
    CHECK(pure::PendingAmmoWarning(state, Kind::NoAmmo, 20, true) == Step::None);
    CHECK(pure::PendingAmmoWarning(state, Kind::LowHealth, 20, true) == Step::None);
    CHECK(pure::PendingAmmoWarning(state, Kind::LowMana, 20, true) == Step::None);
    pure::ObserveAmmo(state, ai::kRangedSubBow, 20);
    CHECK(pure::PendingAmmoWarning(state, Kind::LowAmmo, 20, true) == Step::None);
    pure::ObserveAmmo(state, ai::kRangedSubCrossbow, 20);
    CHECK(pure::PendingAmmoWarning(state, Kind::LowAmmo, 20, true) == Step::None);
    pure::ObserveAmmo(state, ai::kRangedSubNone, 0);
    pure::ObserveAmmo(state, ai::kRangedSubBow, 20);
    CHECK(pure::PendingAmmoWarning(state, Kind::LowAmmo, 20, true) == Step::None);
    pure::ObserveAmmo(state, ai::kRangedSubGun, 20);
    CHECK(pure::PendingAmmoWarning(state, Kind::LowAmmo, 20, true) == Step::VeryLow);
    pure::MarkAmmoWarningSaid(state, Step::VeryLow);
    state = {};
    pure::ObserveAmmo(state, ai::kRangedSubGun, 20);
    CHECK(pure::PendingAmmoWarning(state, Kind::LowAmmo, 20, true) == Step::VeryLow);
}

// The four rows the strategy creates are exactly the four the pure table knows: no row can name a line the host cannot
// find, and no catalog row is left unreachable.
static void TableCoversEveryRow()
{
    CHECK(pure::kSayKindCount == 6);
    for (std::size_t i = 0; i < pure::kSayKindCount; ++i)
    {
        pure::KindLines const& row = pure::kKinds[i];
        CHECK(row.qualifier != nullptr && row.qualifier[0] != '\0');
        CHECK(row.lines != nullptr);
        CHECK(row.count == 3);
        CHECK(pure::FindKind(row.qualifier) == &row);
        for (std::size_t n = 0; n < row.count; ++n)
            CHECK(row.lines[n] != nullptr && row.lines[n][0] != '\0');
    }
}

// The `say it` chat command's line is its own key, outside the strategy rows: no strategy row can fire it and the table's
// row count is unchanged.
static void SayItIsNotASayRow()
{
    CHECK(std::string_view(pure::kSayItLine) == "tb_say_it");
    CHECK(pure::FindKind("say it") == nullptr);
    // Its own 10 s floor: a stamp 9 s old refuses, 10 s old allows, never-said allows.
    CHECK(!pure::MaySay(100, 109, pure::kSayItCooldownSeconds));
    CHECK(pure::MaySay(100, 110, pure::kSayItCooldownSeconds));
    CHECK(pure::MaySay(-1, 0, pure::kSayItCooldownSeconds));
    for (std::size_t i = 0; i < pure::kSayKindCount; ++i)
        for (std::size_t n = 0; n < pure::kKinds[i].count; ++n)
            CHECK(std::string_view(pure::kKinds[i].lines[n]) != pure::kSayItLine);
}

int main()
{
    SayItIsNotASayRow();
    QualifiersMapToRows();
    PicksWrapInsideTheRow();
    AmmoWordsMatchTheWeapon();
    RepeatWindowIsThirtySeconds();
    AmmoWarningsFollowTheRemainingRounds();
    EmptyAmmoWarningRequiresAGroup();
    AmmoWarningsSurviveBlockedSpeechAndResetForNewAmmo();
    TableCoversEveryRow();

    if (g_fail == 0)
        std::printf("test_bot_say_pure: %d checks passed\n", g_checks);
    else
        std::printf("test_bot_say_pure: %d checks, %d failed\n", g_checks, g_fail);
    return g_fail == 0 ? 0 : 1;
}
