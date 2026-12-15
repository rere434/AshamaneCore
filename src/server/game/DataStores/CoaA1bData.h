// SPDX-License-Identifier: GPL-2.0-or-later
// S1 display-only A1b. No activation, creation or character admission here.
#ifndef ASHAMANE_COA_A1B_DATA_H
#define ASHAMANE_COA_A1B_DATA_H

#include "Define.h"

namespace CoaA1bData
{
struct Records
{
    uint32 ClassHash;
    uint32 BaseInfoHash;
    uint32 BaseInfoRecord;
    uint8 Expansion;
};

// Never consult the trial switch for suppression: a stale notice must not leak.
TC_GAME_API bool IsProbeRecord(uint32 tableHash, int32 recordId);
// True only for this process's own optional adapter, never a stock/future table.
TC_GAME_API bool IsPreviewOnlyTable(uint32 tableHash);
// Initialized once before world listeners. Does not confer session eligibility.
TC_GAME_API bool TryGetRecords(Records& out);
}
#endif
