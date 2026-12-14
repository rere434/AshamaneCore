// SPDX-License-Identifier: GPL-2.0-or-later
// Test-only substitutes for the narrow host API. Deliberately NOT the game server.
// The SQL below is executed by a real embedded MariaDB engine; no network or credentials.
#ifndef COA_FIXTURE_H
#define COA_FIXTURE_H
#define EMBEDDED_LIBRARY
#include <mysql.h>
#include <any>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>
using uint32 = std::uint32_t;
using uint64 = std::uint64_t;
using int32 = std::int32_t;
static int assertions = 0;
#define VERIFY(x) do { ++assertions; if (!(x)) { std::cerr << "FAIL: " << __LINE__ << " " << #x << "\n"; std::exit(8); } } while (0)
static uint64 wallTime = 10000000000ULL;
static uint64 steadyTime = 5000;
static void elapse(uint64 ms) { wallTime += ms; steadyTime += ms; }
namespace GameTime
{
    std::chrono::system_clock::time_point GetGameTimeSystemPoint()
    { return std::chrono::system_clock::time_point(std::chrono::milliseconds(wallTime)); }
    std::chrono::steady_clock::time_point GetGameTimeSteadyPoint()
    { return std::chrono::steady_clock::time_point(std::chrono::milliseconds(steadyTime)); }
}
struct Settings
{
    bool enabled = false;
    bool GetBoolDefault(char const* name, bool fallback)
    { return std::string(name)=="Coa.Barbarian.Enable" ? enabled : fallback; }
};
static Settings settings;
static Settings* sConfigMgr = &settings;
static int faults = 0;
#define TC_LOG_ERROR(...) (++faults)

struct Field
{
    uint64 v = 0;
    uint32 GetUInt32() const { VERIFY(v <= 0xffffffffu); return static_cast<uint32>(v); }
    uint64 GetUInt64() const { return v; }
};
struct NumericRow
{
    std::vector<Field> cells;
    Field* Fetch() { return cells.data(); }
};
using QueryResult=std::shared_ptr<NumericRow>;
struct Embedded
{
    MYSQL* db = nullptr;
    unsigned reads = 0, writes = 0;
    bool failUpdate = false;
    bool execute(char const* sql, bool duplicate = false)
    {
        if (!mysql_query(db, sql)) return true;
        if (duplicate && mysql_errno(db)==1062) return false;
        std::cerr << mysql_error(db) << "\n";
        std::exit(9);
    }
    QueryResult Query(char const* sql)
    {
        ++reads;
        execute(sql);
        auto r=mysql_store_result(db);
        VERIFY(r);
        auto row=mysql_fetch_row(r);
        QueryResult out;
        if (row)
        {
            out=std::make_shared<NumericRow>();
            for (unsigned i=0; i<mysql_num_fields(r); ++i)
                out->cells.push_back({std::stoull(row[i])});
        }
        mysql_free_result(r);
        return out;
    }
    void DirectExecute(char const* sql)
    {
        ++writes;
        if (!failUpdate) execute(sql,true);
    }
};
static Embedded CharacterDatabase;

enum { LOCALE_enUS, LOCALE_zhCN, LOCALE_zhTW };
enum { CLASS_WARRIOR=1, CLASS_DEMON_HUNTER=12, BASE_ATTACK=0, SPELL_DAMAGE_CLASS_MELEE=2,
    SPELL_SCHOOL_MASK_NORMAL=1, UNIT_STATE_CANNOT_AUTOATTACK=4, UNIT_FIELD_FLAGS=1,
    UNIT_FLAG_PACIFIED=8, UNIT_FLAG_SERVER_CONTROLLED=16, UNIT_FLAG_STUNNED=32,
    SPELL_AURA_MOD_PACIFY=1, SPELL_AURA_MOD_PACIFY_SILENCE=2, AURA_INTERRUPT_FLAG_MELEE_ATTACK=4 };
namespace rbac { enum { RBAC_PERM_COMMAND_HELP=507 }; }
enum SpellMissInfo { SPELL_MISS_NONE, SPELL_MISS_DODGE, SPELL_MISS_IMMUNE };
static bool roll_chance_f(float chance) { return chance>=100; }

struct SpellInfo
{
    uint32 DmgClass=SPELL_DAMAGE_CLASS_MELEE, school=SPELL_SCHOOL_MASK_NORMAL;
    uint32 StartRecoveryCategory=133, StartRecoveryTime=1500;
    bool positive=false;
    auto GetSchoolMask() const { return school; }
    bool IsPositive() const { return positive; }
};
struct SpellStore
{
    SpellInfo slam;
    bool present=true;
    SpellInfo const* GetSpellInfo(uint32 id) { return present && id==1464 ? &slam : nullptr; }
};
static SpellStore spellStore;
static SpellStore* sSpellMgr=&spellStore;
struct SpellHistory
{
    uint64 end=0;
    bool HasGlobalCooldown(SpellInfo const*) { return wallTime<end; }
    void AddGlobalCooldown(SpellInfo const*,uint32 duration) { end=wallTime+duration; }
};
struct Guid { uint64 value; uint64 GetCounter() const { return value; } };
struct Data
{
    std::unordered_map<std::string,std::any> map;
    template<typename T> void Set(std::string const& k,T v) { map[k]=v; }
    template<typename T> T GetValue(std::string const& k) const
    { auto i=map.find(k);return i==map.end()?T{}:std::any_cast<T>(i->second); }
    bool Exist(std::string const& k) const { return map.count(k)!=0; }
    void Remove(std::string const& k) { map.erase(k); }
};
struct Player;
struct Creature;
struct WorldSession
{
    Player* actor=nullptr;
    uint32 account=17,locale=LOCALE_enUS;
    std::vector<std::string> messages;
    Player* GetPlayer() { return actor; }
    uint32 GetAccountId() const { return account; }
    uint32 GetSessionDbcLocale() const { return locale; }
};
struct ChatHandler
{
    WorldSession* session;
    explicit ChatHandler(WorldSession* s) : session(s) { }
    WorldSession* GetSession() { return session; }
    void SendSysMessage(char const* msg) { session->messages.emplace_back(msg); }
};
struct ChatCommand
{
    char const* name;
    uint32 permission;
    bool console;
    bool (*handler)(ChatHandler*,char const*);
    std::string help;
};
static struct CommandScript* commands=nullptr;
static struct PlayerScript* hooks=nullptr;
static struct WorldScript* boot=nullptr;
struct CommandScript
{
    explicit CommandScript(char const*) { commands=this; }
    virtual ~CommandScript()=default;
    virtual std::vector<ChatCommand> GetCommands() const=0;
};
struct PlayerScript
{
    explicit PlayerScript(char const*) { hooks=this; }
    virtual ~PlayerScript()=default;
    virtual void OnLogin(Player*,bool) {}
    virtual void OnLogout(Player*) {}
    virtual void OnSave(Player*) {}
    virtual void OnCreatureKill(Player*,Creature*) {}
};
struct WorldScript
{
    explicit WorldScript(char const*) { boot=this; }
    virtual ~WorldScript()=default;
    virtual void OnStartup() {}
};

struct Unit
{
    bool alive=true,world=true,creature=false,flight=false,controlled=false,ownerPlayer=false,sameMap=true;
    bool IsAlive() { return alive; }
    bool IsInWorld() { return world; }
    bool IsCreature() { return creature; }
    bool IsInFlight() { return flight; }
    bool IsControlledByPlayer() { return controlled; }
    bool IsCharmedOwnedByPlayerOrPlayer() { return ownerPlayer; }
    bool IsInMap(Player*) { return sameMap; }
    Creature* ToCreature();
};
struct Creature : Unit
{
    uint64 hp=30000,cap=100000;
    bool evading=false;
    Creature() { creature=true; }
    bool HasUnitState(uint32) const { return flight; }
    bool IsEvadingAttacks() { return evading; }
    uint64 GetHealth() { return hp; }
    uint64 GetMaxHealth() { return cap; }
};
Creature* Unit::ToCreature() { return static_cast<Creature*>(this); }

enum { UNIT_STATE_IN_FLIGHT=64, MELEE_HIT_NORMAL=1, SPELL_DIRECT_DAMAGE=2 };
enum { UNIT_MOD_DAMAGE_MAINHAND=3, TOTAL_PCT=4 };
struct CleanDamage
{
    CleanDamage(uint32,uint32,uint32 attack,uint32 outcome)
    { VERIFY(attack==BASE_ATTACK && outcome==MELEE_HIT_NORMAL); }
};
struct SpellNonMeleeDamage
{
    Creature* enemy; uint32 damage=0,absorb=0,cleanDamage=0;
    SpellNonMeleeDamage(Player*,Creature* target,uint32 id,uint32,uint32 school) : enemy(target)
    { VERIFY(id==1464 && school==1); }
};
struct Weapon
{
    uint32 ms=3600;
    Weapon* GetTemplate() { return this; }
    uint32 GetDelay() { return ms; }
};

struct Player : Unit
{
    Data Variables;
    WorldSession session;
    Guid guid;
    Weapon weapon;
    SpellHistory cooldown;
    uint32 level=60,klass=CLASS_WARRIOR;
    Unit* selected=nullptr;
    Unit* victim=nullptr;
    bool combat=false,arena=false,bg=false,charm=false,vehicle=false,mount=false,stun=false;
    bool pacified=false,casting=false,blocked=false,armed=true,lawful=true,visible=true,los=true;
    bool melee=true,face=true,canUse=true,critical=false,otherKill=false;
    bool lateVeto=false,failCredit=false;
    uint32 interrupts=0,missed=0,damageCalls=0,logs=0,mitigated=0,raw=0;
    SpellMissInfo result=SPELL_MISS_NONE;
    explicit Player(uint64 id) : guid{id} { session.actor=this; }
    Guid GetGUID() { return guid; }
    WorldSession* GetSession() { return &session; }
    uint32 getLevel() { return level; }
    uint32 getClass() { return klass; }
    bool InBattleground() { return bg; }
    bool InArena() { return arena; }
    bool IsCharmed() { return charm; }
    bool GetVehicle() { return vehicle; }
    bool IsMounted() { return mount; }
    bool HasUnitState(uint32) { return stun; }
    bool HasFlag(uint32,uint32) { return blocked; }
    bool IsNonMeleeSpellCast(bool) { return casting; }
    bool HasAuraType(uint32) { return pacified; }
    bool IsInCombat() { return combat; }
    bool CanUseAttackType(uint32) { return canUse; }
    Weapon* GetWeaponForAttack(uint32,bool) { return armed ? &weapon : nullptr; }
    Unit* GetSelectedUnit() { return selected; }
    Unit* GetVictim() { return victim; }
    bool IsValidAttackTarget(Unit*) { return lawful; }
    bool CanSeeOrDetect(Unit*,bool,bool) { return visible; }
    bool IsWithinLOSInMap(Unit*) { return los; }
    bool IsWithinMeleeRange(Unit*) { return melee; }
    bool isInFront(Unit*,float) { return face; }
    SpellHistory* GetSpellHistory() { return &cooldown; }
    SpellMissInfo SpellHitResult(Creature*,SpellInfo const*,bool) { return result; }
    float GetUnitCriticalChance(uint32,Creature*) { return critical?100.f:0.f; }
    float GetTotalAttackPowerValue(uint32) { return 379.f; }
    uint32 normalizedMain=1000, normalizedRolls=0;
    float mainHandPct=1.f;
    uint32 CalculateDamage(uint32 attack,bool normalized,bool addTotalPct)
    {
        VERIFY(attack==BASE_ATTACK && normalized && addTotalPct);
        ++normalizedRolls;
        return normalizedMain;
    }
    float GetModifierValue(uint32 mod,uint32 kind) const
    {
        VERIFY(mod==UNIT_MOD_DAMAGE_MAINHAND && kind==TOTAL_PCT);
        return mainHandPct;
    }
    void RemoveAurasWithInterruptFlags(uint32) { ++interrupts; }
    void SendSpellMiss(Creature*,uint32,SpellMissInfo) { ++missed; }
    void CalculateSpellDamageTaken(SpellNonMeleeDamage* d,int32 value,SpellInfo const*,uint32,bool crit)
    {
        raw=value; d->damage=static_cast<uint32>(value)*(crit?2u:1u);
        d->absorb=std::min(d->damage,mitigated); d->damage-=d->absorb;
    }
    void DealDamageMods(Creature*,uint32&,uint32*) {}
    void SendSpellNonMeleeDamageLog(SpellNonMeleeDamage*) { ++logs; }
    uint32 DealDamage(Creature* e,uint32 amount,CleanDamage const* clean,uint32 kind,uint32 school,SpellInfo const* spell,bool durability)
    {
        VERIFY(clean && kind==SPELL_DIRECT_DAMAGE && school==SPELL_SCHOOL_MASK_NORMAL);
        VERIFY(spell==&spellStore.slam && durability);
        ++damageCalls;
        uint32 finalAmount=lateVeto ? 0u : amount;
        e->hp-=std::min<uint64>(e->hp,finalAmount);
        if (!e->hp)
        {
            e->alive=false;
            if (!otherKill) hooks->OnCreatureKill(this,e);
        }
        if (failCredit) CharacterDatabase.failUpdate=true;
        return finalAmount;
    }
    void DealSpellDamage(SpellNonMeleeDamage* d,bool)
    {
        ++damageCalls;
        auto* e=d->enemy;
        e->hp-=std::min<uint64>(e->hp,d->damage);
        if (!e->hp)
        {
            e->alive=false;
            if (!otherKill) hooks->OnCreatureKill(this,e);
        }
    }
};
#endif
