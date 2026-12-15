// SPDX-License-Identifier: GPL-2.0-or-later
// S1 only. One local preview window; its optional trace observes ChrClasses only.
#ifndef ASHAMANE_COA_A1A_TRACE_H
#define ASHAMANE_COA_A1A_TRACE_H

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <mutex>

class WorldSession;

namespace CoaA1a
{
using u32 = std::uint32_t;
using u64 = std::uint64_t;
constexpr u32 Build = 26972, Record = 13, EnUS = 0;
constexpr u32 MaxBaseInfoRecord = 4095;
constexpr int MaxNotice = 2147483646;

struct Probe
{
    u32 table = 0;
    u32 notice = 0;
    u32 baseTable = 0;
    u32 baseNotice = 0;
    u32 baseRecord = 0;
    std::uint8_t expansion = 0;
    bool trace = false;
    explicit operator bool() const noexcept { return table && notice && baseTable && baseNotice && baseRecord; }
    u64 Key() const noexcept { return (u64(table) << 32) | notice; }
    bool Hotfix(u64 key) const noexcept { return bool(*this) && key == Key(); }
    u64 BaseKey() const noexcept { return (u64(baseTable) << 32) | baseNotice; }
    bool Bulk(u32 hash, u32 id) const noexcept { return bool(*this) && hash == table && id == Record; }
    bool AllowsHotfix(u64 key, std::int32_t id) const noexcept
    {
        return bool(*this) && ((key == Key() && id == Record) || (key == BaseKey() && id == std::int32_t(baseRecord)));
    }
    bool AllowsBulk(u32 hash, u32 id) const noexcept
    {
        return Bulk(hash, id) || (bool(*this) && hash == baseTable && id == baseRecord);
    }
};

struct Eligibility
{
    bool enabled = false;
    bool nativeEnabled = false;
    bool loopback = false;
    bool unqueued = false;
    bool expansionAllowed = false;
    bool trace = false;
    u32 build = 0;
    u32 rawLocale = ~u32(0);
    u32 dbcLocale = ~u32(0);
    int notice = 0;
    u32 table = 0;
    bool exactStorage = false;
    u32 baseTable = 0;
    int baseNotice = 0;
    u32 baseRecord = 0;
    std::uint8_t expansion = 0;

    Probe Select() const noexcept
    {
        if (!enabled || nativeEnabled || !loopback || !unqueued || !expansionAllowed || build != Build || rawLocale != EnUS || dbcLocale != EnUS ||
            notice < 1 || notice > MaxNotice || baseNotice < 1 || baseNotice > MaxNotice ||
            notice == baseNotice || baseRecord < 1 || baseRecord > MaxBaseInfoRecord || !table || !baseTable || table == baseTable || !exactStorage)
            return {};
        return {table, u32(notice), baseTable, u32(baseNotice), baseRecord, expansion, trace};
    }
};

// Reject ambiguous probe records and notice-number reuse in the normal runtime catalog.
// A DB-side precheck must also reject duplicates that the loader map could collapse.
template<class Map>
bool NoticesMatch(Map const& catalog, Probe p) noexcept
{
    if (!p)
        return false;
    bool cls = false, base = false;
    for (auto const& item : catalog)
    {
        u64 key = item.first;
        auto record = item.second;
        if ((u32(key) == p.notice || (u32(key >> 32) == p.table && record == Record)) &&
            !(key == p.Key() && record == Record))
            return false;
        if ((u32(key) == p.baseNotice || (u32(key >> 32) == p.baseTable && record == std::int32_t(p.baseRecord))) &&
            !(key == p.BaseKey() && record == std::int32_t(p.baseRecord)))
            return false;
        cls = cls || (key == p.Key() && record == Record);
        base = base || (key == p.BaseKey() && record == std::int32_t(p.baseRecord));
    }
    return cls && base;
}

template<class Classes>
bool CopyPreviewClasses(Classes const& stock, Probe p, Classes& out) noexcept
{
    try
    {
        if (!p || stock.find(Record) != stock.end())
            return false;
        out = stock;
        return out.emplace(Record, p.expansion).second;
    }
    catch (...) { return false; }
}

// Keep the original map if nothing must be hidden; otherwise make a temporary
// ordered copy of only the normally visible catalog. Never modify the manager.
template<class Map, class IsReserved>
bool FilterCatalog(Map const& stock, Probe p, Map& out, IsReserved isReserved)
{
    auto hide = [p, isReserved](auto const& entry)
    {
        return isReserved(u32(entry.first >> 32), entry.second) &&
            !p.AllowsHotfix(entry.first, entry.second);
    };
    auto first = std::find_if(stock.begin(), stock.end(), hide);
    if (first == stock.end())
        return false;
    out.insert(stock.begin(), first);
    for (auto it = std::next(first); it != stock.end(); ++it)
        if (!hide(*it))
            out.insert(*it);
    return true;
}

// Read only the existing, already serialized 8-byte header and target-key slot.
// No packet copy, mutable cursor, other keys, network data, or repeat serialization.
inline bool EncodedAt(std::uint8_t const* data, std::size_t size, std::size_t index, u64 key) noexcept
{
    constexpr std::size_t header = 8, width = 8;
    if (!data || size < header || (size - header) % width)
        return false;
    u32 count = 0;
    for (std::size_t i = 0; i < 4; ++i)
        count |= u32(data[4 + i]) << (8 * i);
    if (count != (size - header) / width || index >= count)
        return false;
    u64 actual = 0;
    for (std::size_t i = 0; i < width; ++i)
        actual |= u64(data[header + index * width + i]) << (8 * i);
    return actual == key;
}

enum class Path : std::uint8_t { Hotfix, Bulk };
enum class End : std::uint8_t { Timeout, Login, Attach, Disconnect };
enum class Kind : std::uint8_t
{
    Open, Catalog, HotfixRequest, HotfixNegative, HotfixSubmit,
    BulkRequest, BulkNegative, BulkSubmit, Close
};

struct Observable
{
    Kind kind;
    unsigned seq;
    bool encoded;
    bool exactRecord;
    bool allowData;
    std::size_t bytes;
    End reason;
};

class Window
{
public:
    using Clock = std::chrono::steady_clock;
    using Now = Clock::time_point (*)() noexcept;
    using Sink = void (*)(Observable const&) noexcept;
    static constexpr auto Duration = std::chrono::seconds(120);

    explicit Window(Sink emit, Now now = &Clock::now) noexcept : emit_(emit), now_(now) {}

    // Atomic fast path is only a hint. All mutable observations, owner pointer,
    // chronology and event emission are serialized by the same mutex.
    bool Fresh() const noexcept { return phase_.load(std::memory_order_acquire) == Phase::Fresh; }

    bool Begin(void const* owner, Eligibility const& eligible)
    {
        auto probe = eligible.Select();
        if (!owner || !probe || !Fresh())
            return false;
        std::lock_guard<std::mutex> lock(mu_);
        if (!Fresh())
            return false;
        owner_ = owner;
        probe_ = probe;
        until_ = now_() + Duration;
        phase_.store(Phase::Open, std::memory_order_release);
        Write(Kind::Open);
        return true;
    }

    Probe Get(void const* owner)
    {
        if (!Potential())
            return {};
        std::lock_guard<std::mutex> lock(mu_);
        return Match(owner) ? probe_ : Probe{};
    }

    void Catalog(void const* owner, Probe expected, bool encoded, bool exactRecord)
    {
        if (!Potential())
            return;
        std::lock_guard<std::mutex> lock(mu_);
        if (Match(owner, expected))
            Write(Kind::Catalog, encoded, exactRecord);
    }

    void Request(void const* owner, Probe expected, Path path)
    {
        if (!Potential())
            return;
        std::lock_guard<std::mutex> lock(mu_);
        if (Match(owner, expected))
            Write(RequestKind(path));
    }

    void Reply(void const* owner, Probe expected, Path path, bool exactRecord, bool allowData, std::size_t bytes)
    {
        if (!Potential())
            return;
        std::lock_guard<std::mutex> lock(mu_);
        if (!Match(owner, expected) || !(seen_ & Flag(RequestKind(path))))
            return;
        bool submit = exactRecord && allowData && bytes > 0;
        auto kind = path == Path::Hotfix ? (submit ? Kind::HotfixSubmit : Kind::HotfixNegative)
                                        : (submit ? Kind::BulkSubmit : Kind::BulkNegative);
        // Never retain or report a size from an unrelated record or storage.
        Write(kind, false, exactRecord, exactRecord && allowData, exactRecord ? bytes : 0);
    }

    void Stop(void const* owner, End reason)
    {
        if (!Potential())
            return;
        std::lock_guard<std::mutex> lock(mu_);
        if (Match(owner))
            Close(reason);
    }

private:
    enum class Phase : std::uint8_t { Fresh, Open, Spent };
    std::atomic<Phase> phase_{Phase::Fresh};
    std::mutex mu_;
    void const* owner_ = nullptr; // Borrowed only for equality. No dereference, output, or ownership.
    Probe probe_{};
    Clock::time_point until_{};
    unsigned seq_ = 0, seen_ = 0;
    Sink emit_;
    Now now_;

    bool Potential() const noexcept { return phase_.load(std::memory_order_acquire) == Phase::Open; }
    bool Match(void const* owner)
    {
        if (!Potential() || !owner || owner != owner_)
            return false;
        if (now_() >= until_)
        {
            Close(End::Timeout);
            return false;
        }
        return true;
    }

    bool Match(void const* owner, Probe expected)
    {
        return Match(owner) && expected && probe_.Key() == expected.Key() && probe_.BaseKey() == expected.BaseKey() && probe_.baseRecord == expected.baseRecord;
    }

    static constexpr unsigned Flag(Kind kind) noexcept { return 1u << static_cast<unsigned>(kind); }
    static constexpr Kind RequestKind(Path path) noexcept
    {
        return path == Path::Hotfix ? Kind::HotfixRequest : Kind::BulkRequest;
    }

    void Write(Kind kind, bool encoded = false, bool exactRecord = false, bool allowData = false,
               std::size_t bytes = 0, End reason = End::Timeout) noexcept
    {
        if (seen_ & Flag(kind))
            return;
        seen_ |= Flag(kind);
        if (probe_.trace && emit_)
            emit_({kind, ++seq_, encoded, exactRecord, allowData, bytes, reason});
    }

    void Close(End reason) noexcept
    {
        Write(Kind::Close, false, false, false, 0, reason);
        owner_ = nullptr;
        probe_ = {};
        phase_.store(Phase::Spent, std::memory_order_release);
    }
};

// Internal game-library hooks; no WorldSession layout or send APIs change.
void Begin(WorldSession const* session, bool verifiedLoopback, bool unqueued) noexcept;
Probe Current(WorldSession const* session) noexcept;
void Catalog(WorldSession const* session, Probe probe, bool encoded, bool exactRecord) noexcept;
void Request(WorldSession const* session, Probe probe, Path path) noexcept;
void Reply(WorldSession const* session, Probe probe, Path path, bool exactRecord, bool allowData,
           std::size_t bytes) noexcept;
void Stop(WorldSession const* session, End reason) noexcept;
}

#endif
