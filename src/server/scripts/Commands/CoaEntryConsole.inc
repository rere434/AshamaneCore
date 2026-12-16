// SPDX-License-Identifier: GPL-2.0-or-later
// Included by cs_character.cpp. Only the offline local test realm accepts this command.
#include <chrono>
#include <thread>

namespace CoaEntry
{
namespace
{
using Creation = WorldPackets::Character::CharacterCreateInfo;
using List = WorldPackets::Character::EnumCharactersResult;

struct Owner
{
    uint32 id;
    uint32 battleNet;
    uint8 expansion;
};

bool LocalOnly(ChatHandler* handler)
{
    return !handler->GetSession() && CoaNative26972::EntryActive() &&
        sConfigMgr->GetBoolDefault("Coa.Native26972.Entry.Console", false) &&
        sConfigMgr->GetStringDefault("BindIP", "") == "127.0.0.1" &&
        !sConfigMgr->GetBoolDefault("Ra.Enable", false) &&
        !sConfigMgr->GetBoolDefault("SOAP.Enabled", false) &&
        !sWorld->GetActiveAndQueuedSessionCount();
}

bool ResolveOwner(uint32 requested, Owner& owner)
{
    auto rows = LoginDatabase.PQuery("SELECT id, battlenet_account, expansion FROM account "
        "WHERE online=0 AND battlenet_account IS NOT NULL AND expansion>=6 "
        "AND (%u=0 OR id=%u) LIMIT 2", requested, requested);
    if (!rows || rows->GetRowCount() != 1)
        return false;
    Field* f = rows->Fetch();
    owner = { f[0].GetUInt32(), f[1].GetUInt32(), f[2].GetUInt8() };
    return owner.id && owner.battleNet && !sWorld->FindSession(owner.id);
}

char const* CheckSaved(Owner const& owner, std::string const& name)
{
    auto stmt = CharacterDatabase.GetPreparedStatement(sWorld->getBoolConfig(CONFIG_DECLINED_NAMES_USED)
        ? CHAR_SEL_ENUM_DECLINED_NAME : CHAR_SEL_ENUM);
    stmt->setUInt32(0, owner.id);
    PreparedQueryResult rows = CharacterDatabase.Query(stmt);
    if (!rows)
        return "EMPTY_LIST";

    List list;
    list.Success = true;
    do
    {
        Field* fields = rows->Fetch();
        if (fields[1].GetString() != name)
            continue;
        list.Characters.emplace_back(fields);
    } while (rows->NextRow());
    if (list.Characters.size() != 1)
        return "NAME_NOT_FOUND";
    auto const& c = list.Characters.front();
    if (c.Class != CoaNative26972::ClassId || c.Race != CoaNative26972::RaceId ||
        c.SpecID != CoaNative26972::SpecId || c.CustomizationFlag ||
        (c.Flags & (CHARACTER_FLAG_RENAME | CHARACTER_FLAG_LOCKED_FOR_TRANSFER | CHARACTER_FLAG_LOCKED_BY_BILLING)))
        return "LIST_IDENTITY";
    if (!Player::ValidateAppearance(c.Race, c.Class, c.Sex, c.HairStyle, c.HairColor, c.Face,
        c.FacialHair, c.Skin, c.CustomDisplay))
        return "LIST_APPEARANCE";
    auto saved = CharacterDatabase.PQuery("SELECT primarySpecialization, activeTalentGroup, health, power1 "
        "FROM characters WHERE guid=" UI64FMTD " AND account=%u", c.Guid.GetCounter(), owner.id);
    if (!saved)
        return "NO_SAVED_ROW";
    Field* f = saved->Fetch();
    if (!CoaNative26972::MatchesIdentity(c.Race, c.Class, f[0].GetUInt32(), f[1].GetUInt8(), c.Level) ||
        !f[2].GetUInt32() || f[3].GetUInt32() > CoaNative26972::Cap)
        return "SAVED_PROFILE";
    WorldPacket const* packet = list.Write();
    return packet && packet->size() > 13 ? "CHECK_OK" : "ENUM_FAILED";
}

char const* CanCreate(Owner const& owner, Creation const& info)
{
    auto const* race = sObjectMgr->GetRaceUnlockRequirement(info.Race);
    if (!race || race->Expansion > owner.expansion || race->AchievementId ||
        sObjectMgr->GetClassExpansionRequirement(info.Class) > owner.expansion ||
        (sWorld->getIntConfig(CONFIG_CHARACTER_CREATING_DISABLED) & 1u) ||
        (sWorld->getIntConfig(CONFIG_CHARACTER_CREATING_DISABLED_RACEMASK) & CoaNative26972::RaceMask) ||
        (sWorld->getIntConfig(CONFIG_CHARACTER_CREATING_DISABLED_CLASSMASK) & CoaNative26972::ClassMask))
        return "CREATION_DISABLED";

    if (sObjectMgr->IsReservedName(info.Name) || !ObjectMgr::GetPlayerGUIDByName(info.Name).IsEmpty())
        return "NAME_UNAVAILABLE";
    auto count = CharacterDatabase.PQuery("SELECT COUNT(*), COUNT(CASE WHEN class=13 THEN 1 END) "
        "FROM characters WHERE account=%u", owner.id);
    auto total = LoginDatabase.PQuery("SELECT CAST(COALESCE(SUM(numchars),0) AS UNSIGNED) "
        "FROM realmcharacters WHERE acctid=%u", owner.id);
    if (!count || !total)
        return "COUNT_FAILED";
    if (count->Fetch()[1].GetUInt64())
        return "ALREADY_EXISTS";
    uint64 here = count->Fetch()[0].GetUInt64();
    if (here >= sWorld->getIntConfig(CONFIG_CHARACTERS_PER_REALM) ||
        total->Fetch()[0].GetUInt64() >= sWorld->getIntConfig(CONFIG_CHARACTERS_PER_ACCOUNT) ||
        (here && sWorld->IsPvPRealm()))
        return "ACCOUNT_LIMIT";
    for (bool create : {false, true})
        if (!Player::ValidateAppearance(info.Race, info.Class, info.Sex, info.HairStyle, info.HairColor,
            info.Face, info.FacialHairStyle, info.Skin, info.CustomDisplay, create))
            return "INVALID_APPEARANCE";
    return nullptr;
}

// SaveToDB uses async-only statements. Keep the wait local to the offline console.
bool WaitForSave(std::string const& name, ObjectGuid guid)
{
    auto const deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    do
    {
        if (ObjectMgr::GetPlayerGUIDByName(name) == guid)
            return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    } while (std::chrono::steady_clock::now() < deadline);
    return false;
}

char const* Create(Owner const& owner, Request const& req)
{
    auto const& a = req.appearance;
    Creation info(req.name, RACE_GNOME, CLASS_COA_BARBARIAN, uint8(req.sex),
        uint8(a[0]), uint8(a[1]), uint8(a[2]), uint8(a[3]), uint8(a[4]), 0);
    if (char const* reason = CanCreate(owner, info))
        return reason;

    WorldSession session(owner.id, std::string(), owner.battleNet, nullptr, SEC_PLAYER,
        owner.expansion, 0, "Win", LOCALE_enUS, 0, false, std::string());
    Player player(&session);
    player.GetMotionMaster()->Initialize();
    if (!player.Create(sObjectMgr->GetGenerator<HighGuid::Player>().Generate(), &info))
    {
        player.CleanupsBeforeDelete();
        return "CREATE_FAILED";
    }
    if (!CoaNative26972::MatchesIdentity(player.getRace(), player.getClass(), player.GetPrimarySpecialization(),
        player.GetActiveTalentGroup(), player.getLevel()) || player.GetPowerType() != POWER_ENERGY)
    {
        player.CleanupsBeforeDelete();
        return "INITIAL_PROFILE";
    }
    player.SetFullPower(POWER_ENERGY);
    player.SetAtLoginFlag(AT_LOGIN_FIRST);
    player.setCinematic(1);
    player.SaveToDB(true);
    auto const guid = player.GetGUID();
    bool const saved = WaitForSave(info.Name, guid);
    if (saved)
    {
        sWorld->UpdateRealmCharCount(owner.id);
        sScriptMgr->OnPlayerCreate(&player);
        sWorld->AddCharacterInfo(guid, owner.id, info.Name, info.Sex, info.Race, info.Class, player.getLevel(), false);
    }
    player.CleanupsBeforeDelete();
    return saved ? "CREATED" : "SAVE_UNCONFIRMED";
}

bool Handle(ChatHandler* handler, char const* args)
{
    if (!LocalOnly(handler))
        return false;
    Request req;
    if (!Parse(args ? args : "", req) || !normalizePlayerName(req.name) ||
        ObjectMgr::CheckPlayerName(req.name, LOCALE_enUS, true) != CHAR_NAME_SUCCESS)
    {
        handler->SendSysMessage("COA Character: INVALID_ARGUMENTS");
        return true;
    }
    Owner owner{};
    if (!ResolveOwner(req.account, owner))
    {
        handler->SendSysMessage("COA Character: ACCOUNT_REQUIRED");
        return true;
    }
    char const* result = req.create ? Create(owner, req) : CheckSaved(owner, req.name);
    handler->PSendSysMessage("COA Character: %s", result);
    return true;
}
}
}
