// SPDX-License-Identifier: GPL-2.0-or-later
// Included by DB2Stores.cpp. This profile exists only in the local world process.
namespace CoaEntryData
{
namespace
{
using namespace CoaNative26972;
constexpr uint32 PowerId = 89;
constexpr uint32 FirstNotice = 202693102;
CoaA1bData::BaseInfoStore Base;
ChrClassesEntry ClassRow{};
ChrSpecializationEntry SpecRow{};
ChrClassesXPowerTypesEntry PowerRow{ PowerId, Energy, ClassId };
LocalizedString ClassName{}, SpecName{}, Description{};

[[noreturn]] void Fail(char const* reason)
{
    TC_LOG_ERROR("server.loading", "COA Entry: %s", reason);
    std::exit(1);
}

void Prepare(std::string const& path, uint32 locale)
{
    if (locale != LOCALE_enUS || sConfigMgr->GetStringDefault("BindIP", "") != "127.0.0.1" ||
        sConfigMgr->GetBoolDefault("Coa.Native26972.A1bPreview.Enable", false) ||
        sConfigMgr->GetBoolDefault("Coa.Native26972.Enable", false))
        Fail("requires loopback, enUS and both previous modes off");

    auto const* warrior = sChrClassesStore.LookupEntry(CLASS_WARRIOR);
    if (!warrior || sChrClassesStore.GetTableHash() != CoaA1bStock::ClassHash ||
        sChrClassesStore.GetLayoutHash() != CoaA1bStock::ClassLayout ||
        sChrSpecializationStore.GetTableHash() != 0xA00F8E60u ||
        sChrClassesXPowerTypesStore.GetTableHash() != 0xC0315ACFu ||
        sChrClassesStore.GetNumRows() != ClassId || sChrSpecializationStore.HasRecord(SpecId) ||
        sChrClassesXPowerTypesStore.HasRecord(PowerId))
        Fail("expected clean 26972 class tables; do not reuse the A1b hotfix schema");

    for (auto const* power : sChrClassesXPowerTypesStore)
        if (power->ClassID == ClassId)
            Fail("unexpected power binding");

    if (!Base.Load(path + "enUS/", locale) || Base.Next() != 226 ||
        !Base.Stage(Base.Next(), RaceId, ClassId) ||
        !_stores.emplace(Base.GetTableHash(), &Base).second)
        Fail("CharBaseInfo layout or race binding");

    for (auto& value : ClassName.Str)
        value = "Barbarian";
    for (auto& value : SpecName.Str)
        value = "Brutality";
    for (auto& value : Description.Str)
        value = "Melee damage";

    ClassRow.ID = ClassId;
    ClassRow.Filename = ClassRow.PetNameToken = "BARBARIAN";
    ClassRow.Name = ClassRow.NameFemale = ClassRow.NameMale = &ClassName;
    ClassRow.CreateScreenFileDataID = warrior->CreateScreenFileDataID;
    ClassRow.SelectScreenFileDataID = warrior->SelectScreenFileDataID;
    ClassRow.LowResScreenFileDataID = warrior->LowResScreenFileDataID;
    ClassRow.IconFileDataID = warrior->IconFileDataID;
    ClassRow.StartingLevel = StartLevel;
    ClassRow.Flags = EntryClassFlags;
    ClassRow.DefaultSpec = SpecId;
    ClassRow.DisplayPower = Energy;
    ClassRow.AttackPowerPerStrength = 1;
    ClassRow.PrimaryStatPriority = warrior->PrimaryStatPriority;

    SpecRow.ID = SpecId;
    SpecRow.Name = SpecRow.FemaleName = &SpecName;
    SpecRow.Description = &Description;
    SpecRow.ClassID = ClassId;
    SpecRow.Role = ROLE_DAMAGE;
    SpecRow.PrimaryStatPriority = warrior->PrimaryStatPriority;
    SpecRow.SpellIconFileID = warrior->IconFileDataID;
    SpecRow.Flags = CHR_SPECIALIZATION_FLAG_RECOMMENDED | CHR_SPECIALIZATION_FLAG_MELEE;

    if (!sChrClassesStore.AddStaticRecord(ClassRow) ||
        !sChrSpecializationStore.AddStaticRecord(SpecRow) ||
        !sChrClassesXPowerTypesStore.AddStaticRecord(PowerRow))
        Fail("class, specialization or power ID collision");
}

void Publish(uint32& maxId)
{
    if (maxId >= FirstNotice)
        Fail("hotfix notice range occupied");

    auto append = [&maxId](DB2StorageBase const& store, int32 id)
    {
        if (!store.HasRecord(id))
            Fail("missing entry record");
        for (auto const& row : _hotfixData)
            if (PAIR64_HIPART(row.first) == store.GetTableHash() && row.second == id)
                Fail("conflicting hotfix record");
        ByteBuffer data;
        store.WriteRecord(id, LOCALE_enUS, data);
        ++maxId;
        if (!data.size() || !_hotfixData.emplace(MAKE_PAIR64(maxId, store.GetTableHash()), id).second)
            Fail("invalid entry payload");
    };
    maxId = FirstNotice - 1;
    append(sChrSpecializationStore, SpecId);
    append(sChrClassesXPowerTypesStore, PowerId);
    append(Base, Base.Next());
    // Keep the unchanged notices 102-104 and refresh class 13 as 105.
    append(sChrClassesStore, ClassId);
    TC_LOG_INFO("server.loading", "COA Entry: four local hotfix records ready");
}
}
}
