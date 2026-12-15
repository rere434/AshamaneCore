// SPDX-License-Identifier: GPL-2.0-or-later
// A1b only. Narrow, length-bounded reader for one two-byte WDC1 layout.
// No other DB2 types, string interpretation, sparse catalog or foreign writes.
#ifndef ASHAMANE_COA_A1B_STOCK_H
#define ASHAMANE_COA_A1B_STOCK_H

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace CoaA1bStock
{
using U8 = std::uint8_t;
using U32 = std::uint32_t;
constexpr U32 ClassHash = 0xF5889D8Cu, BaseHash = 0x3067A8F8u;
constexpr U32 ClassLayout = 0x6F7AB8E7u, BaseLayout = 0x9E9939B8u;
constexpr U32 MaxInput = 262144, MaxProbeId = 4095;
constexpr U8 Race = 7, Class = 13;
#pragma pack(push, 1)
struct Row
{
    U32 Id;
    U8 RaceId, ClassId;
};
#pragma pack(pop)
static_assert(sizeof(Row) == 6, "external id plus byte pair");

using Bytes = std::vector<U8>;
using Rows = std::map<U32, Row>;

// WDC1 fields are little endian. The caller validates each complete section first.
inline U32 Read16(Bytes const& b, std::size_t p)
{
    return U32(b[p]) | (U32(b[p+1]) << 8);
}
inline U32 Read32(Bytes const& b, std::size_t p)
{
    return Read16(b, p) | (Read16(b, p+2) << 16);
}

struct Column
{
    U32 Start = 0, Width = 0, Type = 0, Extra = 0, DefaultValue = 0;
    bool IsSigned = false;
    std::vector<U32> Pallet;
    std::map<U32,U32> Common;

    bool Get(Bytes const& b, std::size_t row, U32 id, U8& value) const
    {
        U32 v = 0;
        if (Type == 2)
        {
            auto i = Common.find(id);
            v = i == Common.end() ? DefaultValue : i->second;
        }
        else
        {
            for (U32 n = 0; n < Width; ++n)
                v |= U32((b[row + (Start+n)/8] >> ((Start+n)%8)) & 1u) << n;
            if (IsSigned && (v & (U32(1) << (Width-1))))
                return false;
            if (Type == 3 || Type == 4)
            {
                if (v >= Pallet.size())
                    return false;
                v = Pallet[v];
            }
        }
        if (v > 255)
            return false;
        value = U8(v);
        return true;
    }
};

inline bool Decode(Bytes const& b, Rows& result)
{
    constexpr U32 Header = 84, Columns = 2, Metadata = 48;
    if (b.size() < Header || b.size() > MaxInput || std::memcmp(b.data(), "WDC1", 4) ||
        Read32(b,20) != BaseHash || Read32(b,24) != BaseLayout)
        return false;
    U32 count = Read32(b,4), size = Read32(b,12), strings = Read32(b,16);
    U32 low = Read32(b,28), high = Read32(b,32), copies = Read32(b,40);
    U32 packed = Read32(b,52), ids = Read32(b,64), common = Read32(b,72), pallet = Read32(b,76);
    // The WDC1 word at +36 is a locale bit mask, not a single locale.
    // This exact CharBaseInfo layout has only two numeric fields and never loads strings.
    // The data-root and localized ChrClasses gates are independent and unchanged.
    if (!count || count > 2048 || size == 0 || size > 32 || strings > 4096 ||
        low > high || high >= MaxProbeId || copies > 8192 || copies % 8 ||
        Read32(b,8) != Columns || Read32(b,48) != Columns || (Read16(b,44) & 1u) ||
        packed > size || Read32(b,56) || Read32(b,60) || ids != 4*count ||
        Read32(b,68) != Metadata || common > MaxInput || pallet > MaxInput || Read32(b,80))
        return false;
    U32 start = Header + 4*Columns, idAt = start + count*size + strings, copyAt = idAt + ids;
    U32 meta = copyAt + copies, palletAt = meta + Metadata, commonAt = palletAt + pallet;
    if (commonAt + common != b.size())
        return false;

    std::set<U32> unique;
    for (U32 n = 0; n < count; ++n)
    {
        U32 id = Read32(b,idAt+4*n);
        if (id < low || id > high || !unique.insert(id).second)
            return false;
    }

    std::array<Column,Columns> fields{};
    for (U32 n = 0; n < Columns; ++n)
    {
        U32 at = meta+24*n;
        auto& c = fields[n];
        c.Type = Read32(b,at+8);
        c.Extra = Read32(b,at+4);
        U32 x = Read32(b,at+12), y = Read32(b,at+16), z = Read32(b,at+20);
        if (c.Type > 4 || c.Extra > MaxInput)
            return false;
        if (c.Type == 2)
        {
            c.DefaultValue = x;
            if (c.Extra % 8)
                return false;
            continue;
        }
        if (c.Type == 0)
        {
            c.Start = Read16(b,at);
            c.Width = 8;
            if (c.Extra || c.Start%8)
                return false;
        }
        else
        {
            if (x >= 8*size || !y || y > 32 || (c.Type == 1 && (z > 1 || c.Extra)) ||
                (c.Type == 4 && z != 1))
                return false;
            c.IsSigned = c.Type == 1 && z == 1;
            c.Start = 8*packed+x;
            c.Width = y;
        }
        if (c.Start+c.Width > 8*size)
            return false;
    }
    U32 cursor = palletAt;
    for (U32 kind : {3u,4u})
        for (auto& c : fields)
            if (c.Type == kind)
            {
                if (!c.Extra || c.Extra%4 || cursor+c.Extra > commonAt)
                    return false;
                for (U32 i = 0; i < c.Extra; i += 4)
                    c.Pallet.push_back(Read32(b,cursor+i));
                cursor += c.Extra;
            }
    if (cursor != commonAt)
        return false;
    for (auto& c : fields)
        if (c.Type == 2)
        {
            if (cursor+c.Extra > b.size())
                return false;
            for (U32 i = 0; i < c.Extra; i += 8)
            {
                U32 id = Read32(b,cursor+i);
                if (!unique.count(id) || !c.Common.emplace(id,Read32(b,cursor+i+4)).second)
                    return false;
            }
            cursor += c.Extra;
        }
    if (cursor != b.size())
        return false;

    Rows rows;
    std::set<std::pair<U8,U8>> pairs;
    for (U32 n = 0; n < count; ++n)
    {
        U32 id = Read32(b,idAt+4*n);
        U8 race = 0, cls = 0;
        if (!fields[0].Get(b,start+n*size,id,race) || !fields[1].Get(b,start+n*size,id,cls) ||
            !race || !cls || cls >= Class)
            return false;
        rows.emplace(id,Row{id,race,cls});
        pairs.emplace(race,cls);
    }
    for (U32 at = copyAt; at < meta; at += 8)
    {
        U32 id = Read32(b,at), parent = Read32(b,at+4);
        auto src = rows.find(parent);
        if (id < low || id > high || src == rows.end() || !unique.count(parent) ||
            !rows.emplace(id,Row{id,src->second.RaceId,src->second.ClassId}).second)
            return false;
    }
    // 7.3.5.26972: independently require gnome warrior/rogue/mage,
    // both demon hunter races and worgen warrior. Reject a transposed schema.
    if (rows.begin()->first != low || rows.rbegin()->first != high ||
        !pairs.count({7,1}) || !pairs.count({7,4}) || !pairs.count({7,8}) ||
        !pairs.count({4,12}) || !pairs.count({10,12}) || !pairs.count({22,1}) ||
        pairs.count({1,7}) || pairs.count({7,12}) || pairs.count({7,13}))
        return false;
    result.swap(rows);
    return true;
}

inline bool LoadFile(std::string const& path, Rows& result)
{
    std::ifstream f(path, std::ios::binary | std::ios::ate);
    if (!f)
        return false;
    std::streamoff len = f.tellg();
    if (len < 84 || len > MaxInput)
        return false;
    Bytes b(static_cast<std::size_t>(len));
    f.seekg(0);
    if (!f.read(reinterpret_cast<char*>(b.data()),len) || f.peek() != std::char_traits<char>::eof())
        return false;
    return Decode(b,result);
}
}
#endif
