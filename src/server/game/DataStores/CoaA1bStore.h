// SPDX-License-Identifier: GPL-2.0-or-later
// Private to DB2Stores.cpp. No global prepared statement or bnet dependency.
#ifndef ASHAMANE_COA_A1B_STORE_H
#define ASHAMANE_COA_A1B_STORE_H

#include "CoaA1bStock.h"
#include "DB2Store.h"
#include "DB2LoadInfo.h"
#include "ByteBuffer.h"

namespace CoaA1bData
{
namespace
{
DB2LoadInfo const* BaseInfoLoadInfo()
{
    static DB2FieldMeta const fields[] =
    {
        { false, FT_INT, "ID" },
        { false, FT_BYTE, "RaceID" },
        { false, FT_BYTE, "ClassID" }
    };
    // The sentinel is deliberately not a prepared statement. This store never
    // calls DB2StorageBase::LoadFromDB or the generic SQL field mapper.
    static DB2LoadInfo const info(fields, 3, CharBaseInfoMeta::Instance(), MAX_HOTFIXDATABASE_STATEMENTS);
    return &info;
}

class BaseInfoStore final : public DB2StorageBase
{
public:
    BaseInfoStore() : DB2StorageBase("CharBaseInfo.db2", BaseInfoLoadInfo()) { }

    bool Load(std::string const& path, uint32 locale) override
    {
        if (locale != LOCALE_enUS || !_rows.empty() ||
            _loadInfo->Meta->GetRecordSize() != sizeof(CoaA1bStock::Row) ||
            _loadInfo->Meta->HasIndexFieldInData() || _loadInfo->Meta->FieldCount != 2 ||
            _loadInfo->Meta->LayoutHash != CoaA1bStock::BaseLayout ||
            !CoaA1bStock::LoadFile(path + _fileName, _rows))
            return false;
        // Reader verified both fields against the actual stock header.
        _tableHash = CoaA1bStock::BaseHash;
        _layoutHash = CoaA1bStock::BaseLayout;
        _fieldCount = 2;
        _next = _rows.rbegin()->first + 1;
        return true;
    }

    bool LoadStringsFrom(std::string const&, uint32) override { return false; }
    void LoadFromDB() override { }
    void LoadStringsFromDB(uint32) override { }
    bool HasRecord(uint32 id) const override { return _rows.count(id) != 0; }
    void WriteRecord(uint32 id, uint32 locale, ByteBuffer& buffer) const override
    {
        auto it = _rows.find(id);
        if (it != _rows.end())
            WriteRecordData(reinterpret_cast<char const*>(&it->second), locale, buffer);
    }
    void EraseRecord(uint32 id) override { _rows.erase(id); }
    uint32 Next() const { return _next; }
    uint32 Count() const { return uint32(_rows.size()); }

    bool Stage(uint32 id, uint8 race, uint8 cls)
    {
        if (!id || id != _next || id > CoaA1bStock::MaxProbeId || HasRecord(id) ||
            race != CoaA1bStock::Race || cls != CoaA1bStock::Class)
            return false;
        _rows.emplace(id, CoaA1bStock::Row{id,race,cls});
        ByteBuffer wire;
        WriteRecord(id, LOCALE_enUS, wire);
        return wire.size() == 2 && wire[0] == race && wire[1] == cls;
    }

    bool Matches(uint32 id) const
    {
        auto it = _rows.find(id);
        return id && id == _next && it != _rows.end() && it->second.Id == id &&
            it->second.RaceId == CoaA1bStock::Race && it->second.ClassId == CoaA1bStock::Class;
    }

private:
    CoaA1bStock::Rows _rows;
    uint32 _next = 0;
};
}
}
#endif
