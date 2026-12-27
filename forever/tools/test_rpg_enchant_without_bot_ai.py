"""A player without a running bot AI has no values to read: PAI_VALUE on it or GetAI(player)-> dereferences null.
The rpg enchant action must not read a target player's bot AI when that player has none."""
from pathlib import Path
import re
import unittest

ROOT = Path(__file__).resolve().parents[2]
SUB_ACTIONS = ROOT / "ai/playerbot/strategy/actions/RpgSubActions.cpp"
GET_AI = "PlayerbotAIStorage::Instance().GetAI(player)"


def read(path):
    return path.read_text().replace("\r\n", "\n")


def unguarded(source):
    """The PAI_VALUE reads and bot AI uses on `player` that no condition around them, and no early exit before
    them, has checked for a bot AI."""
    code = re.sub(r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\\n])*"',
                  lambda m: '""' if m.group(0).startswith('"') else "\n" * m.group(0).count("\n"), source, flags=re.S)
    code = re.sub(r"(?m)^[ \t]*#.*$", "", code)
    bad, chunk, parens, line = [], "", 0, 1
    scopes = [{"header": "", "aliases": set(), "checked": False}]
    for ch in code:
        line += ch == "\n"
        parens += (ch in "([") - (ch in ")]")
        if parens or ch not in "{};":
            chunk += ch
            continue
        text = " ".join(chunk.split())
        chunk = ""
        aliases = set().union(*(s["aliases"] for s in scopes))
        around = [s["header"] for s in scopes] + [text]
        checked = (any(s["checked"] for s in scopes)
                   or any(re.search(r"(?<![!\w])" + re.escape(GET_AI) + r"(?!->)", t) for t in around)
                   or any(re.match(r"(else )?if \(" + re.escape(a) + r"\b", t) for t in around for a in aliases))
        uses_macro = re.search(r"\bP(AI|HAS_AI)_VALUE2?\(", text)
        derefs_ai = (re.search(r"GetAI\(player\)\s*->", text)
                     or any(re.search(r"\b" + re.escape(a) + r"\s*->", text) for a in aliases))
        if not checked and (uses_macro or derefs_ai):
            bad.append((line, text))
        alias = re.search(r"(\w+) = " + re.escape(GET_AI) + "$", text)
        if alias:
            scopes[-1]["aliases"].add(alias.group(1))
        if any(re.match(r"if \(!" + re.escape(a) + r"\) (continue|return\b)", text) for a in aliases):
            scopes[-1]["checked"] = True
        if ch == "{":
            scopes.append({"header": text, "aliases": set(), "checked": False})
        elif ch == "}" and len(scopes) > 1:
            scopes.pop()
    return bad


class RpgEnchantWithoutBotAi(unittest.TestCase):
    def test_every_value_read_of_another_player_is_checked(self):
        self.assertEqual(unguarded(read(SUB_ACTIONS)), [])

    def test_every_read_of_the_targets_trade_is_checked(self):
        code = read(SUB_ACTIONS)
        enchant = code[code.index("bool RpgEnchantAction::Execute("):code.index("bool RpgDuelAction::isUseful(")]
        uses = re.findall(r"([^;{}]*)player->GetTradeData\(\)->HasItem", enchant)
        self.assertEqual(len(uses), 2)
        for before in uses:
            self.assertRegex(before, r"player->GetTradeData\(\) (&&|\|\|) !?$")

    def test_the_scan_sees_an_unchecked_read(self):
        unchecked = """
void F()
{
    Player* player = Other();
    PlayerbotAI* playerAi = PlayerbotAIStorage::Instance().GetAI(player);
    if (playerAi)
        Read(PAI_VALUE2(Item*, "item for spell", 1));
    if (playerAi)
    {
        playerAi->DoSpecificAction("trade", Event(), true);
    }
    Read(PAI_VALUE(bool, "x"));
    if (player->GetTradeData())
        PlayerbotAIStorage::Instance().GetAI(player)->DoSpecificAction("trade", Event(), true);
    playerAi->DoSpecificAction("trade", Event(), true);
}
"""
        self.assertEqual(len(unguarded(unchecked)), 3)

    def test_a_checked_read_passes(self):
        checked = """
void F()
{
    Player* player = Other();
    PlayerbotAI* playerAi = PlayerbotAIStorage::Instance().GetAI(player);
    if (playerAi)
        Read(PAI_VALUE2(Item*, "item for spell", 1));
    if (!playerAi)
        return;
    Read(PAI_VALUE(bool, "x"));
    if (playerAi)
    {
        playerAi->DoSpecificAction("trade", Event(), true);
    }
}
"""
        self.assertEqual(unguarded(checked), [])


if __name__ == "__main__":
    unittest.main()
