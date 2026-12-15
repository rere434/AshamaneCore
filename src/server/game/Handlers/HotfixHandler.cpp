/*
 * Copyright (C) 2008-2018 TrinityCore <https://www.trinitycore.org/>
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License as published by the
 * Free Software Foundation; either version 2 of the License, or (at your
 * option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for
 * more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program. If not, see <http://www.gnu.org/licenses/>.
 */

#include "WorldSession.h"
#include "CoaA1aTrace.h"
#include "CoaA1bData.h"
#include "CoaNative26972.h"
#include "Containers.h"
#include "DB2Stores.h"
#include "GameTime.h"
#include "HotfixPackets.h"
#include "Log.h"
#include "ObjectDefines.h"
#include "World.h"
#include <algorithm>
#include <iterator>

namespace
{
bool IsTrialRestricted(uint32 tableHash, int32 recordID)
{
    // S1 never exposed this optional table. Only the selected new BaseInfo
    // row, not any previously unsupported stock row, may use this channel.
    return !CoaNative26972::EntryActive() &&
        (CoaA1bData::IsProbeRecord(tableHash, recordID) || CoaA1bData::IsPreviewOnlyTable(tableHash));
}
}

void WorldSession::HandleDBQueryBulk(WorldPackets::Hotfix::DBQueryBulk& dbQuery)
{
    DB2StorageBase const* store = sDB2Manager.GetStorage(dbQuery.TableHash);
    if (!store)
    {
        TC_LOG_ERROR("network", "CMSG_DB_QUERY_BULK: %s requested unsupported unknown hotfix type: %u", GetPlayerInfo().c_str(), dbQuery.TableHash);
        return;
    }

    CoaA1a::Probe const probe = CoaA1a::Current(this);
    for (WorldPackets::Hotfix::DBQueryBulk::DBQueryRecord const& record : dbQuery.Queries)
    {
        bool const reserved = IsTrialRestricted(dbQuery.TableHash, int32(record.RecordID));
        if (reserved && !probe.AllowsBulk(dbQuery.TableHash, record.RecordID))
            continue;
        bool const observeClass = probe.trace && probe.Bulk(dbQuery.TableHash, record.RecordID);
        if (observeClass)
            CoaA1a::Request(this, probe, CoaA1a::Path::Bulk);
        WorldPackets::Hotfix::DBReply dbReply;
        dbReply.TableHash = dbQuery.TableHash;
        dbReply.RecordID = record.RecordID;

        if (store->HasRecord(record.RecordID))
        {
            dbReply.Allow = true;
            dbReply.Timestamp = GameTime::GetGameTime();
            store->WriteRecord(record.RecordID, GetSessionDbcLocale(), dbReply.Data);
        }
        else
        {
            TC_LOG_TRACE("network", "CMSG_DB_QUERY_BULK: %s requested non-existing entry %u in datastore: %u", GetPlayerInfo().c_str(), record.RecordID, dbQuery.TableHash);
            dbReply.Timestamp = time(NULL);
        }

        if (reserved && !CoaA1a::Current(this).AllowsBulk(dbQuery.TableHash, record.RecordID))
            continue;
        WorldPacket const* const packet = dbReply.Write();
        SendPacket(packet);
        if (observeClass)
            CoaA1a::Reply(this, probe, CoaA1a::Path::Bulk, store == &sChrClassesStore,
                dbReply.Allow, dbReply.Data.size());
    }
}

void WorldSession::SendAvailableHotfixes(int32 version)
{
    CoaA1a::Probe const probe = CoaA1a::Current(this);
    auto const& stock = sDB2Manager.GetHotfixData();
    std::map<uint64, int32> filtered;
    auto const& catalog = CoaA1a::FilterCatalog(stock, probe, filtered, IsTrialRestricted)
        ? filtered : stock;
    WorldPackets::Hotfix::AvailableHotfixes message(version, catalog);
    WorldPacket const* const packet = message.Write();

    bool encoded = false, exact = false;
    if (probe.trace)
    {
        auto const target = catalog.find(probe.Key());
        bool const found = target != catalog.end();
        encoded = found && packet->size() >= 8 &&
            CoaA1a::EncodedAt(packet->contents(), packet->size(),
                std::size_t(std::distance(catalog.begin(), target)), probe.Key());
        exact = found && target->second == CoaA1a::Record &&
            sDB2Manager.GetStorage(probe.table) == &sChrClassesStore;
    }
    SendPacket(packet);
    if (probe.trace)
        CoaA1a::Catalog(this, probe, encoded, exact);
}

void WorldSession::HandleHotfixRequest(WorldPackets::Hotfix::HotfixRequest& hotfixQuery)
{
    std::map<uint64, int32> const& hotfixes = sDB2Manager.GetHotfixData();
    WorldPackets::Hotfix::HotfixResponse hotfixQueryResponse;
    hotfixQueryResponse.Hotfixes.reserve(hotfixQuery.Hotfixes.size());
    CoaA1a::Probe const probe = CoaA1a::Current(this);
    bool requestedClass = false, classMapped = false, classHasData = false;
    std::size_t classBytes = 0;
    for (uint64 hotfixId : hotfixQuery.Hotfixes)
    {
        bool const observeClass = probe.trace && probe.Hotfix(hotfixId);
        if (observeClass)
        {
            requestedClass = true;
            CoaA1a::Request(this, probe, CoaA1a::Path::Hotfix);
        }
        if (int32 const* hotfix = Trinity::Containers::MapGetValuePtr(hotfixes, hotfixId))
        {
            if (IsTrialRestricted(PAIR64_HIPART(hotfixId), *hotfix) &&
                !probe.AllowsHotfix(hotfixId, *hotfix))
                continue;
            DB2StorageBase const* storage = sDB2Manager.GetStorage(PAIR64_HIPART(hotfixId));

            WorldPackets::Hotfix::HotfixResponse::HotfixData hotfixData;
            hotfixData.ID = hotfixId;
            hotfixData.RecordID = *hotfix;
            if (storage->HasRecord(hotfixData.RecordID))
            {
                hotfixData.Data.emplace();
                storage->WriteRecord(hotfixData.RecordID, GetSessionDbcLocale(), *hotfixData.Data);
            }

            if (observeClass && storage == &sChrClassesStore && hotfixData.RecordID == CoaA1a::Record)
            {
                classMapped = true;
                classHasData = hotfixData.Data.has_value();
                classBytes = classHasData ? hotfixData.Data->size() : 0;
            }
            hotfixQueryResponse.Hotfixes.emplace_back(std::move(hotfixData));
        }
    }

    // Recheck once for the combined response; keep every unrelated response
    // if the bounded preview closed during record preparation.
    if (probe && !CoaA1a::Current(this))
    {
        auto& entries = hotfixQueryResponse.Hotfixes;
        entries.erase(std::remove_if(entries.begin(), entries.end(), [](auto const& entry)
        {
            return IsTrialRestricted(PAIR64_HIPART(entry.ID), entry.RecordID);
        }), entries.end());
    }
    WorldPacket const* const packet = hotfixQueryResponse.Write();
    SendPacket(packet);
    if (requestedClass)
        CoaA1a::Reply(this, probe, CoaA1a::Path::Hotfix, classMapped, classHasData, classBytes);
}
