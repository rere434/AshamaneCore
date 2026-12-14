// SPDX-License-Identifier: GPL-2.0-or-later
// COA / Barbarian. Gameplay decisions only; no client class or DBC overrides.
#ifndef LEA_COA_BARBARIAN_H
#define LEA_COA_BARBARIAN_H

#include <algorithm>
#include <cstdint>
#include <limits>
#include <string>

namespace CoaBarbarian
{
using u32 = std::uint32_t;
using u64 = std::uint64_t;
constexpr u32 Brutality = 31, Ancestry = 33;
constexpr u32 Relentless = 300505, Beheader = 705222, FillLevel = 92083;
constexpr u32 Strike = 802450, Decapitate = 573228, Ramhorn = 805804;
constexpr u32 Cap = 100;
constexpr u64 MaxClock = 253402300799999ULL; // bound untrusted stored wall times

// Persistent columns mirror the character migration. No class ID 12.
struct Profile
{
    u32 spec = 0; // 0 = explicitly retired, not a playable identity
    u32 furyTalent = 0;
    u32 elderTalent = 0;
    u32 energy = Cap;
    u32 energyPart = 0;
    u32 cups = 0;
    u32 cupPart = 0;
    u64 hornReady = 0;
    u64 locked = 0;
    u64 revision = 0;
};

inline bool operator==(Profile const& a, Profile const& b)
{
    return a.spec == b.spec && a.furyTalent == b.furyTalent && a.elderTalent == b.elderTalent &&
        a.energy == b.energy && a.energyPart == b.energyPart && a.cups == b.cups &&
        a.cupPart == b.cupPart && a.hornReady == b.hornReady && a.locked == b.locked &&
        a.revision == b.revision;
}

inline bool ValidSpec(u32 spec) { return spec == Brutality || spec == Ancestry; }
inline bool HasCup(Profile const& p) { return p.spec == Ancestry && p.elderTalent == FillLevel; }
inline bool Valid(Profile const& p)
{
    return (!p.spec || ValidSpec(p.spec)) &&
        (!p.furyTalent || p.furyTalent == Relentless || p.furyTalent == Beheader) &&
        (!p.elderTalent || p.elderTalent == FillLevel) &&
        p.energy <= Cap && p.energyPart < 100 && (p.energy < Cap || !p.energyPart) &&
        p.cups <= 5 && p.cupPart < 2000 && (p.cups < 5 || !p.cupPart) &&
        (HasCup(p) || (!p.cups && !p.cupPart)) &&
        p.hornReady <= MaxClock && p.locked <= MaxClock &&
        p.revision < std::numeric_limits<u64>::max() - 1;
}

struct Session
{
    Profile profile;
    u64 clock = 0;        // monotone while online; separate from wall-clock lockouts
    u64 enragedUntil = 0; // transient, no offline ticking and never restored as an aura
};

inline void Gain(Profile& p, u32 n)
{
    p.energy = std::min(Cap, p.energy + std::min(n, Cap));
    if (p.energy == Cap)
        p.energyPart = 0;
}

inline void Advance(Session& s, u64 now)
{
    if (now <= s.clock)
        return;
    // Ten seconds refills both bars. The bound also prevents integer wrap on bad clocks.
    u32 elapsed = static_cast<u32>(std::min<u64>(now - s.clock, 10000));
    s.clock = now;
    Profile& p = s.profile;
    if (!ValidSpec(p.spec))
        return;
    p.energyPart += elapsed;
    Gain(p, p.energyPart / 100);
    p.energyPart %= 100;
    if (HasCup(p))
    {
        p.cupPart += elapsed;
        p.cups = std::min(5u, p.cups + p.cupPart / 2000);
        p.cupPart = p.cups == 5 ? 0 : p.cupPart % 2000;
    }
}

enum class Command
{
    Invalid, Status, Inspect, Help, EnrollFury, EnrollElder, Retire, PickRelentless, PickBeheader,
    PickFill, ClearTalent, UseStrike, UseDecapitate, UseHorn
};

inline Command Parse(std::string const& arg)
{
    if (arg.empty() || arg == "status") return Command::Status;
    if (arg == "check") return Command::Inspect;
    if (arg == "help") return Command::Help;
    if (arg == "join brutality") return Command::EnrollFury;
    if (arg == "join ancestry") return Command::EnrollElder;
    if (arg == "leave") return Command::Retire;
    if (arg == "talent relentless") return Command::PickRelentless;
    if (arg == "talent beheader") return Command::PickBeheader;
    if (arg == "talent fill") return Command::PickFill;
    if (arg == "talent clear") return Command::ClearTalent;
    if (arg == "strike") return Command::UseStrike;
    if (arg == "decapitate") return Command::UseDecapitate;
    if (arg == "horn") return Command::UseHorn;
    return Command::Invalid;
}

inline u32 Action(Command cmd)
{
    return cmd == Command::UseStrike ? Strike : cmd == Command::UseDecapitate ? Decapitate :
        cmd == Command::UseHorn ? Ramhorn : 0;
}

inline bool Configure(Session& s, Command cmd, bool safe, u64 wall)
{
    Profile& p = s.profile;
    if (!safe || !Valid(p) || p.locked > wall)
        return false;
    switch (cmd)
    {
        case Command::EnrollFury: p.spec = Brutality; break;
        case Command::EnrollElder: p.spec = Ancestry; break;
        case Command::Retire: p.spec = 0; break;
        case Command::PickBeheader:
        case Command::PickRelentless:
            if (p.spec != Brutality) return false;
            p.furyTalent = cmd == Command::PickBeheader ? Beheader : Relentless;
            break;
        case Command::PickFill:
            if (p.spec != Ancestry) return false;
            p.elderTalent = FillLevel;
            break;
        case Command::ClearTalent:
            if (!ValidSpec(p.spec)) return false;
            if (p.spec == Brutality) p.furyTalent = 0;
            else p.elderTalent = 0;
            break;
        default: return false;
    }
    if (!HasCup(p))
        p.cups = p.cupPart = 0;
    s.enragedUntil = 0;
    // Neither re-enrolling nor re-specing erases spent energy, GCD or horn cooldown.
    return true;
}

inline bool Below35(u64 hp, u64 maxHp)
{
    // Exact ratio without multiplication overflow or truncating the threshold.
    if (!hp || hp > maxHp) return false;
    return hp <= (maxHp / 20) * 7 + ((maxHp % 20) * 7 + 19) / 20 - 1;
}

enum class Denied { None, Identity, Busy, Target, Threshold, Spec, Power, Cooldown, Unsupported };

struct Request
{
    u32 id = 0;
    u64 wall = 0;
    u64 hp = 0;
    u64 maxHp = 0;
    bool usable = false; // authoritative map, caster, equipment and global cooldown checks
    bool target = false;
    bool triggered = false;
};

inline Denied Check(Session const& s, Request const& r)
{
    Profile const& p = s.profile;
    if (!Valid(p) || !ValidSpec(p.spec)) return Denied::Identity;
    if (r.triggered || !r.wall || r.wall > MaxClock - 120000) return Denied::Unsupported;
    if (!r.usable || p.locked > r.wall) return Denied::Busy;
    if (r.id == Ramhorn)
    {
        if (p.spec != Ancestry) return Denied::Spec;
        return p.hornReady > r.wall ? Denied::Cooldown : Denied::None;
    }
    if (r.id != Strike && r.id != Decapitate) return Denied::Unsupported;
    if (!r.target || !r.hp || r.hp > r.maxHp) return Denied::Target;
    if (r.id == Decapitate)
    {
        if (p.spec != Brutality) return Denied::Spec;
        if (!Below35(r.hp, r.maxHp)) return Denied::Threshold;
    }
    return p.energy < (r.id == Strike ? 35u : 45u) ? Denied::Power : Denied::None;
}

inline u32 Additional(u32 remaining) { return std::min(55u, remaining / 2); }

struct Outcome
{
    bool landed = false, crit = false, playerControlled = false;
    // Complete skill base, before the per-energy PvE bonus and final hit handling.
    u32 base = 0;
};

struct Result
{
    Denied code = Denied::Unsupported;
    u32 spent = 0, bonus = 0, consumed = 0, cooldown = 0, gcd = 0, raw = 0;
    bool refundOnKill = false;
    bool pendingRelentless = false;
};

inline u32 StrikeBase(float power, u32 weaponMs)
{
    if (!(power >= 0) || power > 10000000.f || !weaponMs || weaponMs > 60000) return 0;
    return static_cast<u32>((291.0 + 0.4 * power) * weaponMs / 2700.0);
}

// The selected level-60 rank is 573228, not the earlier rank 804414.
// Legion supplies a normalized physical main-hand roll, including its own
// percentage modifier. Only the flat part still needs that modifier.
// Reject invalid/out-of-domain host values before converting to signed damage.
inline u32 DecapitateBase(u32 normalizedMain, float mainHandPct)
{
    if (!normalizedMain || !(mainHandPct >= 0.0f)) return 0;
    float const flat = 276.0f * mainHandPct;
    if (!(flat < 2147483648.0f)) return 0;
    u64 const base = u64(normalizedMain) * 220 / 100 + static_cast<u32>(flat);
    return base <= 2147483647 ? static_cast<u32>(base) : 0;
}

// One resolution per command. Re-entry is denied by locked even if a caller tries a second hit.
inline Result Resolve(Session& s, Request const& r, Outcome const& hit)
{
    Result out;
    out.code = Check(s, r);
    if (out.code != Denied::None) return out;
    Profile& p = s.profile;
    out.gcd = (r.id == Strike && s.enragedUntil > s.clock) ? 1050 : 1500;
    p.locked = r.wall + out.gcd;
    if (r.id == Ramhorn)
    {
        out.consumed = p.cups;
        out.cooldown = 120000 - 12000 * out.consumed;
        p.hornReady = r.wall + out.cooldown;
        p.cups = p.cupPart = 0;
        s.enragedUntil = s.clock + 3000;
        return out;
    }
    out.spent = r.id == Strike ? 35 : 45;
    p.energy -= out.spent;
    if (!hit.landed) return out;
    if (r.id == Decapitate)
    {
        out.bonus = Additional(p.energy);
        p.energy -= out.bonus;
        out.spent += out.bonus;
        out.refundOnKill = p.furyTalent == Beheader;
    }
    else if (r.id == Strike && hit.crit && p.spec == Brutality && p.furyTalent == Relentless)
        out.pendingRelentless = true;
    u32 percent = 100 + (hit.playerControlled ? 0 : out.bonus);
    out.raw = static_cast<u32>(std::min<u64>(2147483647, u64(hit.base) * percent / 100));
    return out;
}

// A critical roll is only a candidate. A fully absorbed or vetoed strike grants nothing.
inline bool ConfirmRelentless(Session& s, Result& one, u32 dealt)
{
    bool const refund = one.pendingRelentless && dealt != 0;
    one.pendingRelentless = false;
    if (refund) Gain(s.profile, 10);
    return refund;
}

inline bool ConfirmKill(Session& s, Result& one, bool actualKill)
{
    bool refund = one.refundOnKill && actualKill;
    one.refundOnKill = false;
    if (refund) Gain(s.profile, Cap);
    return refund;
}
}
#endif
