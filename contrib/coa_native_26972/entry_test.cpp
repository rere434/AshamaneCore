// SPDX-License-Identifier: GPL-2.0-or-later
#include "CoaNative26972.h"
#include "CoaEntryCommand.h"
#include <cassert>

namespace n = CoaNative26972;

int main()
{
    CoaEntry::Request req;
    assert(CoaEntry::Parse("create auto Borin 0", req) && req.create && !req.account && req.name == "Borin");
    assert(CoaEntry::Parse("create 42 Hilda 1 2 3 4 5 6", req) && req.account == 42 && req.appearance[4] == 6);
    assert(CoaEntry::Parse("check auto Borin", req) && !req.create);
    assert(!CoaEntry::Parse("create 0 Borin 0", req));
    assert(!CoaEntry::Parse("create -1 Borin 0", req));
    assert(!CoaEntry::Parse("create auto Borin 2", req));
    assert(!CoaEntry::Parse("create auto Borin 0 0 0 1", req));
    assert(!CoaEntry::Parse("create auto Borin 0 0 0 1 0 256", req));
    assert(!CoaEntry::Parse("check auto Borin 1", req));
    assert(!CoaEntry::Parse("delete auto Borin", req));
    static_assert(!n::HandoffGranted && n::ClassId == 13 && n::RaceId == 7);
    static_assert(n::SpecId == 9013 && n::StartLevel == 60);
    static_assert(n::EntryClassFlags == 0x02);
    for (unsigned flags : {0x432u, 0x03au, 0x196u, 0x002u, 0x002u, 0x47au,
        0x01au, 0x002u, 0x086u, 0x602u, 0x00au, 0x84bu})
        assert((flags & n::EntryClassFlags) == n::EntryClassFlags);
    static_assert(n::MatchesEntryArt(1, 0, 0, 1, 0, 0));
    static_assert(!n::MatchesEntryArt(0, 0, 0, 0, 0, 0));
    static_assert(!n::MatchesEntryArt(1, 1, 0, 1, 0, 0));
    for (unsigned cls = 1; cls <= 12; ++cls)
        assert(n::Admits(false, 7, cls) && n::Admits(true, 7, cls, true));

    for (unsigned race = 0; race <= 255; ++race)
    {
        assert(!n::Admits(false, race, 13));
        assert(n::Admits(true, race, 13) == (race == 7));
        assert(!n::Admits(true, race, 13, true));
        assert(n::MatchesIdentity(race, 13, 9013, 0, 60) == (race == 7));
    }
    assert(!n::MatchesIdentity(7, 13, 9013, 1, 60));
    assert(!n::MatchesIdentity(7, 13, 9013, 0, 59));
    assert(!n::MatchesIdentity(7, 13, 581, 0, 60));
    assert(n::SavedPowerField(13, 0) == 57);
    assert(n::SavedPowerField(12, 0) == 56);
}
