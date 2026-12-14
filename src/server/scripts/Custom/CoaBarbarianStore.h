// SPDX-License-Identifier: GPL-2.0-or-later
// SQL for a dedicated CharacterDatabase side table. Only typed integers leave this adapter.
#ifndef LEA_COA_BARBARIAN_STORE_H
#define LEA_COA_BARBARIAN_STORE_H
#include "CoaBarbarian.h"

namespace CoaBarbarian
{
struct Owner
{
    u64 guid;
    u32 account;
};

namespace Sql
{
inline std::string N(u64 value) { return std::to_string(value); }

// The host aborts on unknown table / column (MySQLConnection::_HandleMySQLErrno).
// A metadata-only startup probe must run before the first direct profile query.
// QueryResult is non-null only if all required columns and binding keys match.
inline std::string Probe()
{
    return "SELECT 1 FROM information_schema.TABLES t"
        " WHERE t.TABLE_SCHEMA=DATABASE() AND t.TABLE_NAME='coa_legion_barbarian' AND t.ENGINE='InnoDB'"
        " AND (SELECT COUNT(*) FROM information_schema.COLUMNS c WHERE c.TABLE_SCHEMA=DATABASE()"
        " AND c.TABLE_NAME='characters' AND c.COLUMN_NAME IN ('guid','account','class','level'))=4"
        " AND (SELECT COUNT(*) FROM information_schema.COLUMNS c WHERE c.TABLE_SCHEMA=DATABASE()"
        " AND c.TABLE_NAME=t.TABLE_NAME AND c.COLUMN_KEY='PRI')=1"
        " AND (SELECT COUNT(*) FROM information_schema.COLUMNS c WHERE c.TABLE_SCHEMA=DATABASE()"
        " AND c.TABLE_NAME=t.TABLE_NAME AND c.IS_NULLABLE='NO' AND ("
        "(c.COLUMN_NAME='identity_code' AND c.DATA_TYPE='varchar' AND c.CHARACTER_MAXIMUM_LENGTH>=9)"
        " OR (c.COLUMN_TYPE LIKE '%unsigned%' AND ("
        "(c.DATA_TYPE='bigint' AND c.COLUMN_NAME IN ('guid','horn_ready_ms','gcd_ready_ms','revision')"
        " AND (c.COLUMN_NAME<>'guid' OR c.COLUMN_KEY='PRI'))"
        " OR (c.DATA_TYPE='int' AND c.COLUMN_NAME IN ('account_id','schema_version','spec_id',"
        "'brutality_talent','ancestry_talent','energy','energy_ms','cups','cup_ms'))"
        "))))=14";
}

inline std::string Key(Owner o)
{
    return "guid=" + N(o.guid) + " AND account_id=" + N(o.account) +
        " AND identity_code='barbarian' AND schema_version=1";
}

inline std::string Columns()
{
    return "spec_id,brutality_talent,ancestry_talent,energy,energy_ms,cups,cup_ms,horn_ready_ms,gcd_ready_ms,revision";
}

inline std::string Read(Owner o)
{
    return "SELECT " + Columns() + " FROM coa_legion_barbarian WHERE " + Key(o);
}

// Profile creation is possible only on explicit opt-in. Never redirect a GUID to a new account.
// The first read may fail during a connection loss: falling back to an UPSERT would reset a hero.
inline std::string Join(Owner o, u32 spec)
{
    if (!o.guid || !o.account || !ValidSpec(spec)) return {};
    return "INSERT INTO coa_legion_barbarian (guid,account_id,identity_code,schema_version," +
        Columns() + ") SELECT guid,account,'barbarian',1," + N(spec) +
        ",0,0,100,0,0,0,0,0,1 FROM characters WHERE guid=" + N(o.guid) + " AND account=" + N(o.account) +
        " AND class=1 AND level>=60";
}

inline std::string Update(Owner o, Profile const& p)
{
    if (!o.guid || !o.account || !Valid(p) || !p.revision) return {};
    return "UPDATE coa_legion_barbarian SET spec_id=" + N(p.spec) +
        ",brutality_talent=" + N(p.furyTalent) + ",ancestry_talent=" + N(p.elderTalent) +
        ",energy=" + N(p.energy) + ",energy_ms=" + N(p.energyPart) +
        ",cups=" + N(p.cups) + ",cup_ms=" + N(p.cupPart) +
        ",horn_ready_ms=" + N(p.hornReady) + ",gcd_ready_ms=" + N(p.locked) +
        ",revision=revision+1 WHERE " + Key(o) + " AND revision=" + N(p.revision);
}
}
}
#endif
