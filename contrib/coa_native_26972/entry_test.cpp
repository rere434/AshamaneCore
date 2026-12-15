// SPDX-License-Identifier: GPL-2.0-or-later
#include "CoaNative26972.h"
#include <cassert>

namespace n = CoaNative26972;

int main()
{
    static_assert(!n::HandoffGranted && n::ClassId == 13 && n::RaceId == 7);
    static_assert(n::SpecId == 9013 && n::StartLevel == 60);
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
