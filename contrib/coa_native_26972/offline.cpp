// SPDX-License-Identifier: GPL-2.0-or-later
// In-memory server checks. No sockets, accounts, DB, client assets or live session.
#include "CoaNative26972.h"
#include "AuthenticationPackets.h"
#include "HotfixPackets.h"
#include "SharedDefines.h"
#include "../../src/server/scripts/Custom/CoaBarbarian.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <map>
#include <unordered_map>

namespace n = CoaNative26972;
namespace ref = CoaBarbarian;

namespace
{
unsigned checks = 0;
void Check(bool ok, int line)
{
    ++checks;
    if (!ok)
    {
        std::fprintf(stderr, "FAIL: line %d\n", line);
        std::exit(1);
    }
}
#define REQUIRE(test) Check((test), __LINE__)

// Use the existing server serializer with a synthetic class list, not a socket.
void CheckClassList(bool candidate)
{
    std::unordered_map<uint8, uint8> allowed;
    for (uint8 i = 1; i <= CLASS_DEMON_HUNTER; ++i)
        allowed.emplace(i, i == CLASS_DEMON_HUNTER ? EXPANSION_LEGION : EXPANSION_CLASSIC);
    if (candidate)
        allowed.emplace(n::ClassId, EXPANSION_LEGION);
    auto const expected = allowed;
    WorldPackets::Auth::AuthResponse packet;
    packet.Result = 0;
    packet.SuccessInfo.emplace();
    packet.SuccessInfo->AvailableClasses = &allowed;
    WorldPacket const* data = packet.Write();
    REQUIRE(data && data->size() >= 39 + 2 * expected.size());
    // CP06 serializer: result + flags, realm metadata and entitlement counts.
    REQUIRE(data->read<uint32>(23) == expected.size());
    for (std::size_t i = 0; i < expected.size(); ++i)
    {
        auto id = data->read<uint8>(39 + 2 * i);
        auto expansion = data->read<uint8>(40 + 2 * i);
        auto it = allowed.find(id);
        REQUIRE(it != allowed.end() && it->second == expansion);
        allowed.erase(it);
    }
    REQUIRE(allowed.empty());
}

void CheckCatalog()
{
    // Announcement carries keys, NOT the underlying candidate class record.
    std::map<uint64, int32> catalog = {{1001, int32(n::ClassId)}, {1002, int32(n::Strike)}};
    WorldPackets::Hotfix::AvailableHotfixes a(0, catalog);
    WorldPacket const* p = a.Write();
    REQUIRE(p && p->size() == 8 + catalog.size() * 8);
    REQUIRE(p->read<uint32>(4) == catalog.size());
    REQUIRE(p->read<uint64>(8) == 1001 && p->read<uint64>(16) == 1002);
}
}

int main()
{
    static_assert(n::ClassId == 13 && n::ClassMask == 4096 && n::RaceMask == 64);
    static_assert(n::SpecId == 9013 && n::SkillId == 14913 && n::Strike == 269713);
    static_assert(n::Strike != 1464 && n::Strike != ref::Strike && n::ReferenceStrike == ref::Strike);
    static_assert(n::Energy == POWER_ENERGY && n::Cap == ref::Cap && n::Cost == 35 && n::GcdMs == 1500);
    static_assert(CLASS_DEMON_HUNTER == 12 && PET_SPEC_OVERRIDE_CLASS_INDEX == 14);
    REQUIRE(!n::HandoffGranted);
    for (unsigned id = 1; id <= CLASS_DEMON_HUNTER; ++id)
    {
        REQUIRE(CLASSMASK_ALL_PLAYABLE & (1u << (id - 1)));
        REQUIRE(n::Admits(false, 7, id) && n::Admits(true, 7, id, true));
        REQUIRE(n::SavedPowerField(id, 0) == 56);
        REQUIRE(n::ValidSpecIndex(id, 0, MAX_CLASSES, MAX_SPECIALIZATIONS, false));
        REQUIRE(!n::MatchesIdentity(7, id, 9013, 0, 60));
    }
    REQUIRE(n::ValidSpecIndex(0, 0, MAX_CLASSES, MAX_SPECIALIZATIONS, true));
    REQUIRE(n::ValidSpecIndex(13, 0, MAX_CLASSES, MAX_SPECIALIZATIONS, false));
    REQUIRE(!n::ValidSpecIndex(13, 0, MAX_CLASSES, MAX_SPECIALIZATIONS, true));
    REQUIRE(!n::ValidSpecIndex(-1, 0, MAX_CLASSES, MAX_SPECIALIZATIONS, false));
    REQUIRE(!n::ValidSpecIndex(13, -1, MAX_CLASSES, MAX_SPECIALIZATIONS, false));
    REQUIRE(!n::ValidSpecIndex(14, 0, MAX_CLASSES, MAX_SPECIALIZATIONS, false));
    REQUIRE(!n::ValidSpecIndex(0, MAX_SPECIALIZATIONS, MAX_CLASSES, MAX_SPECIALIZATIONS, false));
    REQUIRE(n::ValidPowerIndex(13, 3, MAX_CLASSES, MAX_POWERS));
    REQUIRE(!n::ValidPowerIndex(MAX_CLASSES, 3, MAX_CLASSES, MAX_POWERS));
    REQUIRE(!n::ValidPowerIndex(13, MAX_POWERS, MAX_CLASSES, MAX_POWERS));
    REQUIRE(!n::ValidPowerIndex(13, -1, MAX_CLASSES, MAX_POWERS));
    REQUIRE(n::SavedPowerField(13, 0) == 57);
    REQUIRE(!n::Admits(false, 7, 13) && n::Admits(true, 7, 13));
    REQUIRE(!n::Admits(true, 1, 13) && !n::Admits(true, 7, 13, true));
    REQUIRE(n::MatchesIdentity(7, 13, 9013, 0, 60));
    REQUIRE(!n::MatchesIdentity(7, 13, 9013, 0, 59));
    REQUIRE(!n::MatchesIdentity(7, 13, 9013, 1, 60));
    REQUIRE(!n::MatchesIdentity(7, 13, 581, 0, 60));
    REQUIRE(n::FixedCost(3, 35, 0));
    REQUIRE(!n::FixedCost(1, 35, 0) && !n::FixedCost(3, 34, 0) && !n::FixedCost(3, 35, 1));
    REQUIRE(n::StrikeBase(1000.f, 2700) == 691);
    REQUIRE(n::StrikeBase(std::numeric_limits<float>::quiet_NaN(), 2700) == 0);
    REQUIRE(n::StrikeBase(-1.f, 2700) == 0 && n::StrikeBase(10.f, 0) == 0);
    unsigned comparisons = 0;
    for (unsigned ap = 0; ap <= 10000; ap += 25)
        for (unsigned delay = 1000; delay <= 4000; delay += 100)
        {
            REQUIRE(n::StrikeBase(float(ap), delay) == ref::StrikeBase(float(ap), delay));
            ++comparisons;
        }
    CheckClassList(false);
    CheckClassList(true);
    CheckCatalog();
    std::printf("N1 offline PASS checks=%u CP06_base_pairs=%u serializer=12+13 catalog=keys-only live=NO\n",
        checks, comparisons);
    return 0;
}
