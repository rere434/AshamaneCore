// SPDX-License-Identifier: GPL-2.0-or-later
// Included once by DB2Stores.cpp after the private store maps. S1 startup only.
// The session layer, not this data layer, decides who can see the two records.
namespace CoaA1bData
{
namespace
{
static_assert(CoaNative26972::Build == 26972 && !CoaNative26972::HandoffGranted);
static_assert(CoaNative26972::ClassId == CoaA1bStock::Class && CLASS_COA_BARBARIAN == 13);
static_assert(CoaNative26972::RaceId == CoaA1bStock::Race && RACE_GNOME == 7 && EXPANSION_LEGION == 6);

struct Trial
{
    BaseInfoStore Store;
    uint32 ClassNotice = 0;
    uint32 BaseNotice = 0;
    uint32 PriorNotice = 0;
    bool ClassSeen = false;
    bool BaseSeen = false;
    bool Conflict = false;
    bool Registered = false;
    bool Published = false;
};

// Initialization and all registration/erasure occur before accepting sessions.
// After startup there are no data-layer mutations or reload hooks.
Trial& State()
{
    static Trial state;
    return state;
}

bool EqualText(char const* s, char const* wanted)
{
    return s && std::strcmp(s,wanted) == 0;
}

bool ClassMatches()
{
    auto const* c = sChrClassesStore.LookupEntry(13);
    auto const* w = sChrClassesStore.LookupEntry(CLASS_WARRIOR);
    auto const* d = sChrClassesStore.LookupEntry(CLASS_DEMON_HUNTER);
    if (!c || !w || !d || c->ID != 13 || w->ID != 1 || d->ID != 12 ||
        sChrClassesStore.GetTableHash() != CoaA1bStock::ClassHash ||
        sChrClassesStore.GetLayoutHash() != CoaA1bStock::ClassLayout ||
        !EqualText(w->Filename,"WARRIOR") || !EqualText(d->Filename,"DEMONHUNTER") ||
        !EqualText(c->Filename,"BARBARIAN") || !EqualText(c->PetNameToken,"BARBARIAN") ||
        c->StartingLevel != 1 || c->Flags || c->CinematicSequenceID || c->DefaultSpec ||
        c->DisplayPower || c->SpellClassSet || c->AttackPowerPerStrength ||
        c->AttackPowerPerAgility || c->RangedAttackPowerPerAgility || c->PrimaryStatPriority ||
        c->IconFileDataID != w->IconFileDataID ||
        c->CreateScreenFileDataID != w->CreateScreenFileDataID ||
        c->SelectScreenFileDataID != w->SelectScreenFileDataID ||
        c->LowResScreenFileDataID != w->LowResScreenFileDataID)
        return false;
    for (auto const* text : {c->Name, c->NameFemale, c->NameMale})
        if (!text || !EqualText(text->Str[LOCALE_enUS],"Barbarian"))
            return false;
    return true;
}

bool DatabaseNamesMatch()
{
    auto hot = sConfigMgr->GetStringDefault("Coa.Native26972.A1bPreview.HotfixSchema","");
    auto world = sConfigMgr->GetStringDefault("Coa.Native26972.A1bPreview.WorldSchema","");
    std::string const prefix("coa_a1b_");
    if (hot.compare(0,prefix.size(),prefix) != 0 || hot.size() < prefix.size()+12 ||
        hot.size() > prefix.size()+16 || hot.find_first_not_of("0123456789abcdef",prefix.size()) != std::string::npos ||
        hot == world || world.size() < 5 || world.size() > 64 ||
        world.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_") != std::string::npos ||
        world == "world" || world == "ashamane_world" || world == "trinity_world" ||
        world.find("spp") != std::string::npos || world.find("prod") != std::string::npos ||
        world.find("live") != std::string::npos || world.find("cp06") != std::string::npos)
        return false;
    QueryResult h = HotfixDatabase.Query("SELECT DATABASE()");
    QueryResult w = WorldDatabase.Query("SELECT DATABASE()");
    return h && w && h->Fetch()[0].GetString() == hot && w->Fetch()[0].GetString() == world;
}

bool NoGlobalGrant()
{
    QueryResult q = WorldDatabase.Query("SELECT "
        "(SELECT COUNT(*) FROM class_expansion_requirement WHERE classID=13), "
        "(SELECT COUNT(*) FROM character_template_class WHERE Class=13)");
    return q && !q->Fetch()[0].IsNull() && !q->Fetch()[1].IsNull() &&
        !q->Fetch()[0].GetUInt64() && !q->Fetch()[1].GetUInt64();
}

bool CheckAndStage(Trial& t)
{
    auto classId = sConfigMgr->GetIntDefault("Coa.Native26972.A1bPreview.ClassNoticeId",0);
    auto baseId = sConfigMgr->GetIntDefault("Coa.Native26972.A1bPreview.BaseInfoNoticeId",0);
    if (classId <= 0 || classId >= 2147483646 || baseId != classId+1)
        return false;
    QueryResult q = HotfixDatabase.Query(
        "SELECT RecordID, RaceID, ClassID, VerifiedBuild, StockRows, StockMaxID, ClassNoticeID, "
        "BaseNoticeID, TableHash, ClassTableHash, PriorNoticeID FROM coa_a1b_char_base_info LIMIT 2");
    if (!q || q->GetRowCount() != 1)
        return false;
    Field* f = q->Fetch();
    for (unsigned i = 0; i < 11; ++i)
        if (f[i].IsNull())
            return false;
    if (f[3].GetUInt16() != 26972 || f[4].GetUInt32() != t.Store.Count() ||
        f[5].GetUInt32() != t.Store.Next()-1 || f[6].GetUInt32() != uint32(classId) ||
        f[7].GetUInt32() != uint32(baseId) || f[8].GetUInt32() != CoaA1bStock::BaseHash ||
        f[9].GetUInt32() != CoaA1bStock::ClassHash || f[10].GetUInt32() >= uint32(classId))
        return false;
    QueryResult clean = HotfixDatabase.Query("SELECT "
        "(SELECT COUNT(*) FROM chr_classes WHERE ID=13 AND VerifiedBuild=26972), "
        "(SELECT COUNT(*) FROM chr_classes WHERE ID IN (1,12) OR ID<1 OR ID>13), "
        "(SELECT COUNT(*) FROM chr_classes_locale WHERE ID IN (1,12) OR ID<1 OR ID>12)");
    if (!clean || clean->Fetch()[0].GetUInt64() != 1 || clean->Fetch()[1].GetUInt64() ||
        clean->Fetch()[2].GetUInt64())
        return false;
    t.ClassNotice = uint32(classId);
    t.BaseNotice = uint32(baseId);
    t.PriorNotice = f[10].GetUInt32();
    return t.Store.Stage(f[0].GetUInt32(),f[1].GetUInt8(),f[2].GetUInt8());
}

void Prepare(std::string const& root, uint32 locale)
{
    if (!sConfigMgr->GetBoolDefault("Coa.Native26972.A1bPreview.Enable",false))
        return;
    Trial& t = State();
    if (sConfigMgr->GetBoolDefault("Coa.Native26972.Enable",false) || locale != LOCALE_enUS ||
        t.Registered || _stores.count(CoaA1bStock::BaseHash) ||
        sDB2Manager.GetStorage(CoaA1bStock::ClassHash) != &sChrClassesStore ||
        !DatabaseNamesMatch() || !NoGlobalGrant())
    {
        TC_LOG_ERROR("server.loading","COA A1b: preview closed (settings, schema or existing world grant)");
        return;
    }
    if (!t.Store.Load(root+"enUS/",locale))
    {
        TC_LOG_ERROR("server.loading","COA A1b: preview closed (CharBaseInfo file or stock witnesses)");
        return;
    }
    if (!ClassMatches() || !CheckAndStage(t))
    {
        TC_LOG_ERROR("server.loading","COA A1b: preview closed (class or isolated probe record)");
        return;
    }
    // Provisional registration for ordinary S1 LoadHotfixData, not publication.
    t.Registered = _stores.emplace(t.Store.GetTableHash(),&t.Store).second;
}

void Observe(uint32 id, uint32 hash, int32 record, bool deleted)
{
    Trial& t = State();
    if (!t.Registered)
        return;
    if (hash == CoaA1bStock::ClassHash && record == 13 && id == t.ClassNotice && !deleted && !t.ClassSeen)
        t.ClassSeen = true;
    else if (hash == CoaA1bStock::BaseHash && record == int32(t.Store.Next()) && id == t.BaseNotice && !deleted && !t.BaseSeen)
        t.BaseSeen = true;
    else if (id >= t.ClassNotice || (t.PriorNotice && id == t.PriorNotice) ||
        hash == CoaA1bStock::BaseHash || (hash == CoaA1bStock::ClassHash && (record <= 1 || record >= 12)))
        t.Conflict = true;
}

void Complete()
{
    Trial& t = State();
    if (!t.Registered)
        return;
    auto a = _hotfixData.find(MAKE_PAIR64(t.ClassNotice,CoaA1bStock::ClassHash));
    auto b = _hotfixData.find(MAKE_PAIR64(t.BaseNotice,CoaA1bStock::BaseHash));
    if (t.ClassSeen && t.BaseSeen && !t.Conflict && a != _hotfixData.end() && a->second == 13 &&
        b != _hotfixData.end() && b->second == int32(t.Store.Next()) && ClassMatches() &&
        t.Store.Matches(t.Store.Next()) && sDB2Manager.GetStorage(CoaA1bStock::BaseHash) == &t.Store)
    {
        t.Published = true;
        TC_LOG_INFO("server.loading","COA A1b: two display records ready; no creation or login grant");
        return;
    }
    // S1 hotfix request handling assumes a non-null store for every advertised key.
    for (auto it = _hotfixData.begin(); it != _hotfixData.end(); )
        if (PAIR64_HIPART(it->first) == CoaA1bStock::BaseHash)
            it = _hotfixData.erase(it);
        else
            ++it;
    _stores.erase(CoaA1bStock::BaseHash);
    t.Registered = false;
    TC_LOG_ERROR("server.loading","COA A1b: preview closed (missing, stale, duplicate or deleted notices)");
}
}

bool IsProbeRecord(uint32 tableHash, int32 recordId)
{
    if (recordId == 13 && (tableHash == CoaA1bStock::ClassHash ||
        (tableHash && tableHash == sChrClassesStore.GetTableHash())))
        return true;
    auto const& t = State();
    return tableHash == CoaA1bStock::BaseHash && t.Store.Next() && recordId == int32(t.Store.Next());
}

bool IsPreviewOnlyTable(uint32 tableHash)
{
    auto const& t = State();
    return tableHash == CoaA1bStock::BaseHash && t.Registered &&
        sDB2Manager.GetStorage(tableHash) == &t.Store;
}

bool TryGetRecords(Records& out)
{
    out = {};
    auto const& t = State();
    if (!t.Published || !t.Registered || !ClassMatches() || !t.Store.Matches(t.Store.Next()) ||
        sDB2Manager.GetStorage(CoaA1bStock::ClassHash) != &sChrClassesStore ||
        sDB2Manager.GetStorage(CoaA1bStock::BaseHash) != &t.Store)
        return false;
    out = {sChrClassesStore.GetTableHash(),t.Store.GetTableHash(),t.Store.Next(),uint8(EXPANSION_LEGION)};
    return true;
}
}
