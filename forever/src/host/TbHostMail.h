// The chat half of bot mail and trade gold: the `sendmail <name> <item link|money>` whisper and
// the `trade <money>` whisper, both claimed before the engine's inbox. The pure rules are
// host/TbHostMailPure.h; this file reads the world (mailbox, bags, purse) and calls the core's
// own handlers. `.bot trade <bot> <money>` shares the same gold placement.
#pragma once

#include <optional>
#include <string>
#include <string_view>

class Player;

namespace tbhost
{
namespace mail
{
struct SendMailResult
{
    std::string text;
    char const* error = nullptr;
    bool replyToWhisper = true;
};

std::optional<SendMailResult> TrySendMailWhisper(Player* bot, Player* sender, std::string_view text);

// True when the whisper is a `sendmail` or `trade <money>` line: it is answered here (an accepted
// order or a refusal) and never reaches the engine. `bot` is the whisper's receiver.
bool HandleWhisper(Player* bot, Player* sender, std::string const& text);
} // namespace mail
} // namespace tbhost
