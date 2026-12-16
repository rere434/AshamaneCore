// SPDX-License-Identifier: GPL-2.0-or-later
// N1.0: server contract. No client records. A candidate is NOT permission to activate.
#ifndef ASHAMANE_COA_NATIVE_26972_H
#define ASHAMANE_COA_NATIVE_26972_H

#include <cstdint>

namespace CoaNative26972
{
using u32 = std::uint32_t;
constexpr u32 Build = 26972, ClassId = 13, RaceId = 7, SpecId = 9013, SkillId = 14913;
// Only bit shared by all 12 playable classes in the 26972 client table.
constexpr u32 EntryClassFlags = 0x02;
constexpr u32 Strike = 269713, ReferenceStrike = 802450, StartLevel = 60;
constexpr u32 ClassMask = 1u << (ClassId - 1), RaceMask = 1u << (RaceId - 1);
constexpr u32 Energy = 3, Cap = 100, Cost = 35, GcdCategory = 133, GcdMs = 1500;

// Until the supported client capability / ID review has actually passed, this
// edition may be built and tested offline only. Opting in cannot bypass C0.
constexpr bool HandoffGranted = false;

constexpr bool Admits(bool active, u32 race, u32 cls, bool hasTemplate = false)
{
    return cls != ClassId || (active && race == RaceId && !hasTemplate);
}

constexpr bool MatchesIdentity(u32 race, u32 cls, u32 spec, u32 group, u32 level)
{
    return race == RaceId && cls == ClassId && spec == SpecId && !group && level >= StartLevel;
}

constexpr bool FixedCost(int power, int amount, int optional)
{
    return power == int(Energy) && amount == int(Cost) && !optional;
}

constexpr bool ValidSpecIndex(int cls, int order, int classes, int slots, bool petOverride)
{
    return cls >= 0 && cls < classes && order >= 0 && order < slots && (!petOverride || cls == 0);
}

constexpr bool ValidPowerIndex(int cls, int power, int classes, int powers)
{
    return cls >= 0 && cls < classes && power >= 0 && power < powers;
}

// CP06 Ancestral Strike. Main hand template delay, not haste-modified swing time.
// No normalization or extra triggered hit. Native physical hit handling follows.
inline u32 StrikeBase(float ap, u32 delayMs)
{
    if (!(ap >= 0) || ap > 10000000.f || !delayMs || delayMs > 60000)
        return 0;
    return static_cast<u32>((291.0 + 0.4 * ap) * delayMs / 2700.0);
}

// CHAR_SEL_CHARACTER: health=56, power1=57. Do not change old character loads.
constexpr u32 SavedPowerField(u32 cls, u32 slot)
{
    return (cls == ClassId ? 57u : 56u) + slot;
}

bool Requested();
bool Active();
bool EntryRequested();
bool EntryActive();
constexpr bool MatchesEntryArt(u32 icon, u32 create, u32 select, u32 stockIcon, u32 stockCreate, u32 stockSelect)
{
    return icon && icon == stockIcon && create == stockCreate && select == stockSelect;
}
inline bool CanEnter() { return Active() || EntryActive(); }
bool Initialize(u32 realmBuild);
}
#endif
