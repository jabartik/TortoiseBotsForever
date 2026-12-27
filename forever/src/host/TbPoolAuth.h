#pragma once

#include "DatabaseEnv.h"
#include "AccountMgr.h"
#include "host/pool/TbPoolRegistry.h"

#include <cstdint>
#include <set>
#include <string>
#include <utility>

namespace TortoiseBots::pool
{
// The core returns zero both for an absent account and for a failed lookup.
inline bool ReadAccountId(std::string const& username, std::uint32_t& id)
{
    id = AccountMgr::GetId(username);
    if (id)
        return true;
    std::string escaped = username;
    LoginDatabase.EscapeString(escaped);
    std::string const sql = "SELECT COUNT(*) FROM `account` WHERE `username` = '" + escaped + "'";
    QueryResult count = LoginDatabase.Query(sql.c_str());
    return count && count->Fetch()[0].GetUInt64() == 0;
}

inline QueryCallback ReadAccountNameAsync(std::uint32_t accountId)
{
    std::string const sql = "SELECT `username` FROM `account` WHERE `id` = " + std::to_string(accountId);
    return LoginDatabase.AsyncQuery(sql.c_str());
}

// Takes out the ids whose account answers with a name that is no pool name, in one read (AccountMgr::GetName asks once per id).
// An id without an answer (a deleted account, or the auth database silent) stays: unknown is counted.
inline void DropForeignAccounts(std::set<std::uint32_t>& ids)
{
    if (ids.empty())
        return;                 // `IN ()` is no SQL
    std::string list;
    for (std::uint32_t const id : ids)
        list += (list.empty() ? "" : ",") + std::to_string(id);
    QueryResult result = LoginDatabase.Query(("SELECT `id`, `username` FROM `account` WHERE `id` IN (" + list + ")").c_str());
    if (!result)
        return;
    do
    {
        Field* fields = result->Fetch();
        std::string const name = fields[1].GetString();
        if (!name.empty() && !world::IsPoolAccountName(name))
            ids.erase(fields[0].GetUInt32());
    } while (result->NextRow());
}

// AccountMgr reads the current e-mail but cannot enumerate accounts or prove
// that the stamp was there at registration. Never infer it from the name.
inline bool ReadPoolRegistrations(std::vector<Account>& accounts, std::uint32_t& failedId, std::set<std::uint32_t>& online)
{
    QueryResult schema = LoginDatabase.Query(
        "SELECT COUNT(*) FROM information_schema.COLUMNS WHERE TABLE_SCHEMA = DATABASE() AND TABLE_NAME = 'account' "
        "AND COLUMN_NAME IN ('id', 'username', 'reg_mail', 'battlenet_account', 'last_login', 'online')");
    if (!schema || schema->Fetch()[0].GetUInt64() != 6)
        return false;

    QueryResult count = LoginDatabase.Query("SELECT COUNT(*) FROM `account` WHERE `username` LIKE 'TBPOOL____'");
    if (!count)
        return false;
    auto const expected = count->Fetch()[0].GetUInt64();
    if (!expected)
        return true;

    QueryResult rows = LoginDatabase.Query(
        "SELECT `id`, `username`, `reg_mail`, `battlenet_account`, `last_login`, `online` FROM `account` WHERE `username` LIKE 'TBPOOL____'");
    if (!rows || rows->GetRowCount() != expected)
        return false;
    do
    {
        Field* f = rows->Fetch();
        Account account;
        account.id = f[0].GetUInt32();
        account.username = f[1].GetString();
        if (!world::IsPoolAccountName(account.username) || account.username.compare(0, 6, "TBPOOL") != 0)
            continue;
        account.stamp = f[2].GetString();
        if (account.username == "TBPOOL0000" ||
            !f[3].IsNull() || !f[4].IsNull() || !world::IsPoolStamp(account.stamp) ||
            CheckAccount(account) != world::PoolAccountCheck::Trusted)
        {
            failedId = account.id;
            return false;
        }
        // Logged in is the caller's question: it matters only for an account with a character here. (The core marks no bot
        // session online, so this is a client's doing, not another realm's bots.)
        if (f[5].GetUInt8())
            online.insert(account.id);
        accounts.push_back(std::move(account));
    } while (rows->NextRow());
    return true;
}
}
