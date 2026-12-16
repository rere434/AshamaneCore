// SPDX-License-Identifier: GPL-2.0-or-later
// N1.0: world readiness is not evidence of native client UI support.
#include "CoaNative26972.h"
#include "Config.h"
#include "DB2Stores.h"
#include "ItemTemplate.h"
#include "Log.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "Spell.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "World.h"
#include <algorithm>
#include <cstring>

namespace CoaNative26972
{
static_assert(CLASS_COA_BARBARIAN == ClassId && CLASS_DEMON_HUNTER == 12 && RACE_GNOME == RaceId);
static_assert(TALENT_SPEC_COA_BRUTALITY == SpecId && POWER_ENERGY == Energy);
static_assert(MAX_CLASSES == 14 && PET_SPEC_OVERRIDE_CLASS_INDEX == 14);
static_assert((CLASSMASK_ALL_PLAYABLE & 0x0fffu) == 0x0fffu && (CLASSMASK_ALL_PLAYABLE & ClassMask));
static_assert(Strike != 1464 && Strike != ReferenceStrike);

namespace
{
// Written once during world initialization, before the client listener is started.
bool ready = false;
bool entryReady = false;

bool Reject(char const* gate)
{
    TC_LOG_ERROR("server.loading", "COA N1: cannot enable probe (%s)", gate);
    return false;
}

bool ValidClass()
{
    auto const* c = sChrClassesStore.LookupEntry(ClassId);
    auto const* s = sChrSpecializationStore.LookupEntry(SpecId);
    auto const* energy = sDB2Manager.GetPowerTypeEntry(POWER_ENERGY);
    if (!c || !c->Filename || std::strcmp(c->Filename, "BARBARIAN") ||
        c->DefaultSpec != SpecId || c->StartingLevel != StartLevel || c->DisplayPower != Energy ||
        !c->AttackPowerPerStrength || !sChrClassesStore.LookupEntry(CLASS_DEMON_HUNTER) ||
        !sChrRacesStore.LookupEntry(RaceId) || !energy || energy->MaxBasePower != int(Cap))
        return false;
    if (EntryRequested())
    {
        // 26972 uses zero for both warrior screen files. Only the icon is required.
        auto const* stock = sChrClassesStore.LookupEntry(CLASS_WARRIOR);
        if (!stock || c->Flags != EntryClassFlags || !(stock->Flags & EntryClassFlags) ||
            !MatchesEntryArt(c->IconFileDataID, c->CreateScreenFileDataID, c->SelectScreenFileDataID,
            stock->IconFileDataID, stock->CreateScreenFileDataID, stock->SelectScreenFileDataID))
            return false;
    }
    else if (!c->IconFileDataID || !c->CreateScreenFileDataID || !c->SelectScreenFileDataID)
        return false;
    if (!s || s->ClassID != ClassId || s->OrderIndex || s->Role != ROLE_DAMAGE ||
        !(s->Flags & CHR_SPECIALIZATION_FLAG_MELEE) || !(s->Flags & CHR_SPECIALIZATION_FLAG_RECOMMENDED) ||
        (s->Flags & CHR_SPECIALIZATION_FLAG_PET_OVERRIDE_SPEC) || !s->SpellIconFileID ||
        sDB2Manager.GetDefaultChrSpecializationForClass(ClassId) != s ||
        sDB2Manager.GetChrSpecializationByIndex(ClassId, 0) != s)
        return false;
    for (auto const* entry : sChrSpecializationStore)
        if (entry->ClassID == ClassId && entry != s)
            return false;
    for (int p = 0; p < MAX_POWERS; ++p)
        if (sDB2Manager.GetPowerIndexByClass(Powers(p), ClassId) != (p == POWER_ENERGY ? 0u : uint32(MAX_POWERS)))
            return false;
    return true;
}

bool ValidGrant(PlayerInfo const& info)
{
    auto const* line = sSkillLineStore.LookupEntry(SkillId);
    auto const* rc = sDB2Manager.GetSkillRaceClassInfo(SkillId, RaceId, ClassId);
    if (!line || line->CategoryID != SKILL_CATEGORY_CLASS || !line->SpellIconFileID ||
        !rc || rc->Availability != 1 || rc->RaceMask != RaceMask || rc->ClassMask != ClassMask ||
        rc->MinLevel > int(StartLevel) || std::count(info.skills.begin(), info.skills.end(), rc) != 1)
        return false;
    auto const* grant = sDB2Manager.GetSpecializationSpells(SpecId);
    if (!grant || grant->size() != 1 || !grant->front() ||
        grant->front()->SpellID != Strike || grant->front()->OverridesSpellID)
        return false;
    unsigned links = 0;
    for (auto const* a : sSkillLineAbilityStore)
        if (a->Spell == Strike || a->SkillLine == SkillId)
        {
            // Display only. The specialization is the only learn path.
            if (a->Spell != Strike || a->SkillLine != SkillId || a->AcquireMethod ||
                a->RaceMask != RaceMask || a->ClassMask != ClassMask || a->SupercedesSpell)
                return false;
            ++links;
        }
    return links == 1 && std::find(info.customSpells.begin(), info.customSpells.end(), Strike) == info.customSpells.end()
        && std::find(info.castSpells.begin(), info.castSpells.end(), Strike) == info.castSpells.end();
}

bool ValidStrike()
{
    auto const* spell = sSpellMgr->GetSpellInfo(Strike);
    if (!sSpellStore.LookupEntry(Strike) || !spell || spell->DmgClass != SPELL_DAMAGE_CLASS_MELEE ||
        spell->GetSchoolMask() != SPELL_SCHOOL_MASK_NORMAL || spell->SpellLevel != StartLevel ||
        spell->StartRecoveryCategory != GcdCategory || spell->StartRecoveryTime != GcdMs ||
        spell->RecoveryTime || spell->CategoryRecoveryTime || !spell->RangeEntry ||
        !(spell->RangeEntry->Flags & SPELL_RANGE_MELEE) || spell->IsPassive() || spell->IsChanneled() ||
        spell->IsAutoRepeatRangedSpell() || spell->IsNextMeleeSwingSpell() ||
        spell->HasAttribute(SPELL_ATTR0_HIDDEN_CLIENTSIDE) || spell->HasAttribute(SPELL_ATTR0_HIDE_IN_COMBAT_LOG) ||
        (spell->CastTimeEntry && (spell->CastTimeEntry->Base || spell->CastTimeEntry->Minimum || spell->CastTimeEntry->PerLevel)))
        return false;

    bool hasDifficultyCosts = false;
    auto costs = sDB2Manager.GetSpellPowers(Strike, DIFFICULTY_NONE, &hasDifficultyCosts);
    if (hasDifficultyCosts || costs.size() != 1 || !costs[0])
        return false;
    auto const* cost = costs[0];
    if (cost->OrderIndex || !FixedCost(cost->PowerType, cost->ManaCost, cost->OptionalCost) ||
        cost->PowerCostPct || cost->PowerPctPerSecond || cost->RequiredAuraSpellID || cost->PowerCostMaxPct ||
        cost->ManaCostPerLevel || cost->ManaPerSecond || cost->AltPowerBarID || cost->PowerDisplayID)
        return false;

    unsigned misc = 0, effects = 0;
    for (auto const* m : sSpellMiscStore)
        if (m->SpellID == Strike)
        {
            if (m->DifficultyID || m->SpellIconFileDataID <= 0 || m->LaunchDelay || m->Speed)
                return false;
            ++misc;
        }
    for (auto const* e : sSpellEffectStore)
        if (e->SpellID == Strike)
        {
            if (e->Effect != SPELL_EFFECT_SCHOOL_DAMAGE || e->DifficultyID || e->EffectIndex ||
                e->ImplicitTarget[0] != TARGET_UNIT_TARGET_ENEMY || e->ImplicitTarget[1] ||
                e->EffectTriggerSpell || e->EffectAura || e->EffectChainTargets > 1 ||
                e->EffectRadiusIndex[0] || e->EffectRadiusIndex[1])
                return false;
            ++effects;
        }
    return misc == 1 && effects == 1;
}
}

bool Requested()
{
    return HandoffGranted && sConfigMgr->GetBoolDefault("Coa.Native26972.Enable", false);
}

bool Active()
{
    return ready;
}

bool EntryRequested()
{
    static bool const enabled = sConfigMgr->GetBoolDefault("Coa.Native26972.Entry.Enable", false);
    return enabled;
}

bool EntryActive()
{
    return entryReady;
}

bool Initialize(u32 realmBuild)
{
    ready = false;
    entryReady = false;
    bool const entry = EntryRequested();
    if (!entry && !sConfigMgr->GetBoolDefault("Coa.Native26972.Enable", false))
        return true;
    if (!entry && !Requested())
        return Reject("C0_CLIENT_LOADING_UNCONFIRMED");
    if (realmBuild != Build || sWorld->getIntConfig(CONFIG_EXPANSION) != EXPANSION_LEGION ||
        sWorld->getIntConfig(CONFIG_MAX_PLAYER_LEVEL) < StartLevel ||
        (sWorld->getIntConfig(CONFIG_CHARACTER_CREATING_DISABLED_CLASSMASK) & ClassMask))
        return Reject("BUILD_OR_WORLD");
    if (!ValidClass())
        return Reject("CLASS_SPEC_OR_POWER");

    auto const& expansions = sObjectMgr->GetClassExpansionRequirements();
    auto expansion = expansions.find(ClassId);
    if (expansion == expansions.end() || expansion->second != EXPANSION_LEGION)
        return Reject("CLASS_EXPANSION_REQUIREMENT");
    PlayerInfo const* info = sObjectMgr->GetPlayerInfo(RaceId, ClassId);
    if (!info || !info->levelInfo || !info->levelInfo[StartLevel-1].stats[STAT_STRENGTH] ||
        !info->displayId_m || !info->displayId_f)
        return Reject("START_PROFILE");
    for (u32 race = 1; race < MAX_RACES; ++race)
        if (race != RaceId && sObjectMgr->GetPlayerInfo(race, ClassId))
            return Reject("EXTRA_CLASS_RACE_PAIR");

    if (entry)
    {
        entryReady = true;
        TC_LOG_INFO("server.loading", "COA Entry: gnome class 13 ready for creation and login, no custom spell grant");
        return true;
    }
    if (!ValidGrant(*info))
        return Reject("SPEC_GRANT_OR_BOOK_LINK");
    if (!ValidStrike())
        return Reject("SPELL_OR_COST");
    ready = true;
    TC_LOG_INFO("server.loading", "COA N1: server records ready; no claim of client acceptance");
    return true;
}
}
