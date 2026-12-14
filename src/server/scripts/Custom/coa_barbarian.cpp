// SPDX-License-Identifier: GPL-2.0-or-later
// Player opt-in. The game owns the actor, target, hit roll, immunity and mitigation.
// No template edits, generated server-side spell records or new packet opcodes.
#include "CoaBarbarianStore.h"
#include "Common.h"
#include "Chat.h"
#include "Config.h"
#include "Creature.h"
#include "DatabaseEnv.h"
#include "GameTime.h"
#include "Item.h"
#include "ItemTemplate.h"
#include "Log.h"
#include "Player.h"
#include "RBAC.h"
#include "Random.h"
#include "ScriptMgr.h"
#include "SpellHistory.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "WorldSession.h"
#include <atomic>
#include <chrono>
#include <sstream>

namespace
{
namespace bb = CoaBarbarian;
std::string const StateKey = "coa.legion.barbarian.v1";
constexpr uint32 Proxy = 1464; // existing Arms Slam template; only physical resolution, combat log and GCD
constexpr char const* Instructions =
    "COA | .coa join brutality / join ancestry / status / leave | "
    ".coa talent beheader / talent relentless / talent fill / talent clear | "
    ".coa strike / decapitate / horn";

bb::u64 RealNow()
{
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        GameTime::GetGameTimeSystemPoint().time_since_epoch()).count();
}

bb::u64 OnlineNow()
{
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        GameTime::GetGameTimeSteadyPoint().time_since_epoch()).count();
}

bool Chinese(WorldSession* session)
{
    return session && (session->GetSessionDbcLocale() == LOCALE_zhCN || session->GetSessionDbcLocale() == LOCALE_zhTW);
}

bool Enabled() { return sConfigMgr->GetBoolDefault("Coa.Barbarian.Enable", false); }
std::atomic<bool> Verified(false);

class BarbarianBoot final : public WorldScript
{
public:
    BarbarianBoot() : WorldScript("coa_legion_barbarian_preflight") { }
    void OnStartup() override
    {
        Verified.store(false);
        if (!Enabled()) return;
        if (CharacterDatabase.Query(bb::Sql::Probe().c_str()))
            Verified.store(true);
        else
            TC_LOG_ERROR("scripts", "COA Barbarian disabled: check characters migration, then restart.");
    }
};

bool TemplateReady(SpellInfo const* slam)
{
    return slam && slam->DmgClass == SPELL_DAMAGE_CLASS_MELEE &&
        slam->GetSchoolMask() == SPELL_SCHOOL_MASK_NORMAL && slam->StartRecoveryCategory == 133 &&
        slam->StartRecoveryTime && !slam->IsPositive();
}

bool Carrier(Player* p)
{
    return p && p->GetSession() && p->getClass() == CLASS_WARRIOR && p->getLevel() >= 60;
}

bb::Owner Identify(Player* p)
{
    return {p->GetGUID().GetCounter(),p->GetSession()->GetAccountId()};
}

bool Fetch(bb::Owner owner, bb::Profile& profile)
{
    if (!Verified.load()) return false;
    if (QueryResult rows = CharacterDatabase.Query(bb::Sql::Read(owner).c_str()))
    {
        Field* f = rows->Fetch();
        bb::Profile in{f[0].GetUInt32(), f[1].GetUInt32(), f[2].GetUInt32(),
            f[3].GetUInt32(), f[4].GetUInt32(), f[5].GetUInt32(), f[6].GetUInt32(),
            f[7].GetUInt64(), f[8].GetUInt64(), f[9].GetUInt64()};
        if (!bb::Valid(in) || !in.revision) return false;
        profile = in;
        return true;
    }
    return false;
}

// CharacterDatabase::DirectExecute has no affected-row result in this core.
// Do not publish a spend or deal damage until the exact next revision reads back.
bool Save(Player* p, bb::Session& local)
{
    if (!Verified.load()) return false;
    bb::Owner id = Identify(p);
    std::string update = bb::Sql::Update(id,local.profile);
    bb::Profile saved, expected = local.profile;
    ++expected.revision;
    if (!update.empty())
    {
        CharacterDatabase.DirectExecute(update.c_str());
        if (Fetch(id,saved) && saved == expected)
        {
            local.profile = saved;
            p->Variables.Set(StateKey,local);
            return true;
        }
    }
    p->Variables.Remove(StateKey);
    TC_LOG_ERROR("scripts", "COA Barbarian: save did not verify. Profile suspended until relog.");
    return false;
}

void Flush(Player* p)
{
    if (!Carrier(p) || !p->Variables.Exist(StateKey) || !Enabled()) return;
    auto s = p->Variables.GetValue<bb::Session>(StateKey);
    if (!bb::ValidSpec(s.profile.spec)) return;
    auto before = s.profile;
    bb::Advance(s,OnlineNow());
    if (!(before == s.profile)) Save(p,s);
}

// Capture only a kill credited to this character within this exact direct-damage call.
struct KillFrame
{
    Player* owner;
    Creature* victim;
    bool killed;
};
thread_local KillFrame* CurrentStrike = nullptr;
struct StrikeScope
{
    KillFrame* previous;
    explicit StrikeScope(KillFrame& frame) : previous(CurrentStrike) { CurrentStrike = &frame; }
    ~StrikeScope() { CurrentStrike = previous; }
    StrikeScope(StrikeScope const&) = delete;
    StrikeScope& operator=(StrikeScope const&) = delete;
};

class BarbarianPlayer final : public PlayerScript
{
public:
    BarbarianPlayer() : PlayerScript("coa_legion_barbarian_player") { }
    void OnLogin(Player* p, bool) override
    {
        if (!Carrier(p) || !Enabled() || !Verified.load()) return;
        p->Variables.Remove(StateKey);
        bb::Session s;
        if (!Fetch(Identify(p),s.profile)) return;
        s.clock = OnlineNow();
        p->Variables.Set(StateKey,s);
        if (bb::ValidSpec(s.profile.spec))
            ChatHandler(p->GetSession()).SendSysMessage(Chinese(p->GetSession()) ?
                "野蛮人已读档。输入 .coa status 查看资源，.coa help 查看操作。" : "COA: Barbarian restored. .coa status");
    }
    void OnSave(Player* p) override { Flush(p); }
    void OnLogout(Player* p) override
    {
        Flush(p);
        p->Variables.Remove(StateKey);
    }
    void OnCreatureKill(Player* p, Creature* creature) override
    {
        if (CurrentStrike && CurrentStrike->owner == p && CurrentStrike->victim == creature)
            CurrentStrike->killed = true;
    }
};

bool Ready(Player* p)
{
    return p->IsInWorld() && p->IsAlive() && !p->InBattleground() && !p->InArena() &&
        !p->IsCharmed() && !p->GetVehicle() && !p->IsMounted() && !p->IsInFlight() &&
        !p->HasUnitState(UNIT_STATE_CANNOT_AUTOATTACK) &&
        !p->HasFlag(UNIT_FIELD_FLAGS,UNIT_FLAG_PACIFIED | UNIT_FLAG_SERVER_CONTROLLED | UNIT_FLAG_STUNNED) && !p->IsNonMeleeSpellCast(true) &&
        !p->HasAuraType(SPELL_AURA_MOD_PACIFY) && !p->HasAuraType(SPELL_AURA_MOD_PACIFY_SILENCE);
}

// No target identifier, attack result, resource value, duration or amount comes from chat.
Creature* SelectedEnemy(Player* p)
{
    Unit* target = p->GetSelectedUnit();
    if (!target || target != p->GetVictim() || !target->IsCreature() || !target->IsInWorld() ||
        !target->IsAlive() || !target->IsInMap(p) || target->IsInFlight() ||
        target->IsControlledByPlayer() || target->IsCharmedOwnedByPlayerOrPlayer() ||
        target->ToCreature()->IsEvadingAttacks() || !p->IsValidAttackTarget(target) ||
        !p->CanSeeOrDetect(target,false,true) || !p->IsWithinLOSInMap(target) ||
        !p->IsWithinMeleeRange(target) || !p->isInFront(target,3.14159265f))
        return nullptr;
    return target->ToCreature();
}

void Report(ChatHandler* h, bb::Session const& s)
{
    auto const& p = s.profile;
    bool zh = Chinese(h->GetSession());
    if (!bb::ValidSpec(p.spec))
    {
        h->SendSysMessage(zh ? "未启用野蛮人。残暴：.coa join brutality ／ 先祖：.coa join ancestry" :
            "COA: inactive. .coa join brutality | .coa join ancestry");
        return;
    }
    auto remain = [](bb::u64 end, bb::u64 now){ return end > now ? end - now : 0; };
    bool fury = p.spec == bb::Brutality;
    bb::u32 talent = fury ? p.furyTalent : p.elderTalent;
    std::ostringstream out;
    if (zh)
    {
        out << "野蛮人 / " << (fury ? "残暴" : "先祖") << " / "
            << (talent == bb::Beheader ? "斩首者" : talent == bb::Relentless ? "无情" :
                talent == bb::FillLevel ? "酒杯" : "未选天赋")
            << " / 能量 " << p.energy << "/100 / 共享冷却 " << remain(p.locked,RealNow()) << " 毫秒";
        if (!fury)
            out << " / 酒杯 " << p.cups << "/5 / 狂怒冷却 " << remain(p.hornReady,RealNow())
                << " 毫秒 / 狂怒剩余 " << remain(s.enragedUntil,s.clock) << " 毫秒";
        h->SendSysMessage(out.str().c_str());
        return;
    }
    out << "COA Barbarian / " << (fury ? "Brutality" : "Ancestry")
        << " | " << (talent == bb::Beheader ? "Beheader" : talent == bb::Relentless ? "Relentless" :
                    talent == bb::FillLevel ? "Fill Level" : "no talent")
        << " | Energy " << p.energy << "/100 | GCD " << remain(p.locked,RealNow()) << " ms";
    if (!fury)
        out << " | Tankard " << p.cups << "/5 | Horn " << remain(p.hornReady,RealNow())
            << " ms | Enrage " << remain(s.enragedUntil,s.clock) << " ms";
    out << (fury ? " | strike / decapitate" : " | strike / horn");
    h->SendSysMessage(out.str().c_str());
}

bool Tell(ChatHandler* h, char const* text) { h->SendSysMessage(text); return true; }

bool Help(ChatHandler* h)
{
    if (!Chinese(h->GetSession())) return Tell(h,Instructions);
    h->SendSysMessage("60 级起用战士载体。脱战加入：.coa join brutality（残暴）或 .coa join ancestry（先祖）。");
    h->SendSysMessage("残暴：.coa talent beheader（斩杀致死回满能量）或 .coa talent relentless（祖先打击暴击且造成伤害回 10）。");
    h->SendSysMessage("先祖：.coa talent fill（2 秒一杯）。满杯用 .coa horn，羊角狂怒冷却由 120 秒减到 60 秒。");
    h->SendSysMessage("先对怪物普攻，再用 .coa strike；残暴可在怪物生命低于 35% 时用 .coa decapitate。");
    return Tell(h,"查资源 .coa status，查数据 .coa check，退天赋 .coa talent clear，停用 .coa leave。");
}

bool Inspect(ChatHandler* h, Player* p)
{
    auto const* slam = sSpellMgr->GetSpellInfo(Proxy);
    bool zh = Chinese(h->GetSession());
    std::ostringstream info;
    info << (zh ? "角色表 " : "Characters ") << (Verified.load() ? "OK" : "OFF")
         << (zh ? " / 1464 物理模板 " : " / 1464 physical ") << (TemplateReady(slam) ? "OK" : "OFF")
         << (zh ? " / 战士载体 " : " / Warrior 60+ ") << (Carrier(p) ? "OK" : "OFF");
    if (Carrier(p))
        info << (zh ? " / 主手 " : " / Weapon ") << (p->GetWeaponForAttack(BASE_ATTACK,true) ? "OK" : "OFF")
             << (zh ? " / 已加入 " : " / Active ")
             << (bb::ValidSpec(p->Variables.GetValue<bb::Session>(StateKey).profile.spec) ? "YES" : "NO");
    return Tell(h,info.str().c_str());
}
char const* Explain(bb::Denied code, bool zh)
{
    if (zh)
    {
        switch (code)
        {
            case bb::Denied::Busy: return "当前无法行动，或共享冷却尚未结束。";
            case bb::Denied::Threshold: return "斩杀需要目标生命值严格低于 35%。";
            case bb::Denied::Target: return "请先面向选中的敌对怪物，进入近战范围并开启普通攻击。";
            case bb::Denied::Power: return "能量不足。祖先打击需 35，斩杀至少需 45。";
            case bb::Denied::Spec: return "当前专精不可用。";
            case bb::Denied::Cooldown: return "羊角狂怒尚在冷却。";
            default: return "角色尚未启用野蛮人，请先输入 .coa help。";
        }
    }
    switch (code)
    {
        case bb::Denied::Busy: return "COA: not ready or GCD.";
        case bb::Denied::Threshold: return "COA: Decapitate requires target health below 35%.";
        case bb::Denied::Target: return "COA: select your current melee creature, within reach and face it.";
        case bb::Denied::Power: return "COA: not enough Energy.";
        case bb::Denied::Spec: return "COA: wrong specialization.";
        case bb::Denied::Cooldown: return "COA: Ramhorn Rage is cooling down.";
        default: return "COA: no active combat profile.";
    }
}

// Legion's DealSpellDamage discards DealDamage's return value. For a pending
// Relentless strike only, use the same terminal path once, retaining the result
// after mitigation and creature/script damage hooks. The 1464 template has
// already passed TemplateReady; SelectedEnemy permits only hostile creatures.
uint32 DealForRelentless(Player* p, Creature* enemy, SpellInfo const* slam, SpellNonMeleeDamage const& hit)
{
    if (!enemy->IsAlive() || enemy->HasUnitState(UNIT_STATE_IN_FLIGHT) || enemy->IsEvadingAttacks())
        return 0;
    CleanDamage clean(hit.cleanDamage,hit.absorb,BASE_ATTACK,MELEE_HIT_NORMAL);
    return p->DealDamage(enemy,hit.damage,&clean,SPELL_DIRECT_DAMAGE,SPELL_SCHOOL_MASK_NORMAL,slam,true);
}

bool Use(ChatHandler* h, Player* p, bb::Session& s, bb::u32 action)
{
    bool zh = Chinese(p->GetSession());
    if (CurrentStrike || !Ready(p) || !p->CanUseAttackType(BASE_ATTACK))
        return Tell(h,zh ? "当前不能攻击。" : "COA: cannot attack now.");
    auto* weapon = p->GetWeaponForAttack(BASE_ATTACK,true);
    if (!weapon || !weapon->GetTemplate()) return Tell(h,zh ? "请装备可用的主手。" : "COA: equip a usable main hand.");
    auto const* slam = sSpellMgr->GetSpellInfo(Proxy);
    if (!TemplateReady(slam))
        return Tell(h,zh ? "1464 物理模板或共享冷却不匹配，未扣能量。" : "COA: unsupported 26972 physical/GCD template. Nothing spent.");

    bool self = action == bb::Ramhorn;
    Creature* enemy = self ? nullptr : SelectedEnemy(p);
    bb::Request request{action,RealNow(),enemy ? enemy->GetHealth() : 0,enemy ? enemy->GetMaxHealth() : 0,
        !p->GetSpellHistory()->HasGlobalCooldown(slam),enemy != nullptr,false};
    auto rejected = bb::Check(s,request);
    if (rejected != bb::Denied::None) return Tell(h,Explain(rejected,zh));
    bb::Outcome hit;
    SpellMissInfo miss = SPELL_MISS_NONE;
    if (enemy)
    {
        miss = p->SpellHitResult(enemy,slam,false);
        hit.landed = miss == SPELL_MISS_NONE;
        hit.crit = hit.landed && roll_chance_f(p->GetUnitCriticalChance(BASE_ATTACK,enemy));
        hit.playerControlled = enemy->IsControlledByPlayer();
        hit.base = action == bb::Strike ?
            bb::StrikeBase(p->GetTotalAttackPowerValue(BASE_ATTACK),weapon->GetTemplate()->GetDelay()) :
            bb::DecapitateBase(p->CalculateDamage(BASE_ATTACK,true,true),
                               p->GetModifierValue(UNIT_MOD_DAMAGE_MAINHAND,TOTAL_PCT));
        if (!hit.base) return Tell(h,zh ? "武器伤害数据缺失，未扣能量。" : "COA: missing weapon damage. Nothing spent.");
    }
    auto outcome = bb::Resolve(s,request,hit);
    if (outcome.code != bb::Denied::None) return Tell(h,Explain(outcome.code,zh));
    if (!Save(p,s)) return Tell(h,zh ? "未能确认写入，动作已停止。请核对数据库并重登。" : "COA: write failed. Action withheld; check storage and re-login.");

    p->GetSpellHistory()->AddGlobalCooldown(slam,outcome.gcd);
    if (self)
    {
        std::ostringstream message;
        if (zh)
            message << "羊角狂怒：消耗 " << outcome.consumed << " 杯，冷却 " << outcome.cooldown/1000 << " 秒。";
        else
            message << "COA: Ramhorn Rage. Spent " << outcome.consumed
                    << " cups; cooldown " << outcome.cooldown/1000 << " s.";
        h->SendSysMessage(message.str().c_str());
    }
    else if (enemy)
    {
        p->RemoveAurasWithInterruptFlags(AURA_INTERRUPT_FLAG_MELEE_ATTACK);
        if (!hit.landed)
        {
            p->SendSpellMiss(enemy,Proxy,miss);
            h->SendSysMessage(zh ? "未命中，只扣基础能量。" : "COA: attack did not land. Base cost only.");
        }
        else
        {
            // Preserve host armor, mitigation, absorb, damage log and creature death processing.
            SpellNonMeleeDamage damage(p,enemy,Proxy,0,SPELL_SCHOOL_MASK_NORMAL);
            p->CalculateSpellDamageTaken(&damage,static_cast<int32>(outcome.raw),slam,BASE_ATTACK,hit.crit);
            p->DealDamageMods(enemy,damage.damage,&damage.absorb);
            p->SendSpellNonMeleeDamageLog(&damage);
            KillFrame frame{p,enemy,false};
            uint32 dealt = 0;
            {
                StrikeScope guard(frame);
                if (outcome.pendingRelentless)
                    dealt = DealForRelentless(p,enemy,slam,damage);
                else
                    p->DealSpellDamage(&damage,true);
            }
            if (bb::ConfirmRelentless(s,outcome,dealt) && !Save(p,s))
                return Tell(h,zh ? "无情返能尚未确认，请重新登录核对。" : "COA: Relentless refund unconfirmed; re-login to verify.");
            if (bb::ConfirmKill(s,outcome,frame.killed && damage.damage != 0))
            {
                if (!Save(p,s)) return Tell(h,zh ? "无法确认能量返还，请重新登录核对。" : "COA: refund unconfirmed; re-login to verify.");
                h->SendSysMessage(zh ? "斩首者已回满能量。" : "COA: Beheader restored full Energy.");
            }
        }
    }
    Report(h,s);
    return true;
}

class BarbarianCommands final : public CommandScript
{
public:
    BarbarianCommands() : CommandScript("coa_legion_barbarian_commands") { }
    std::vector<ChatCommand> GetCommands() const override
    {
        // Reuse the ordinary help visibility gate. Console, target GUIDs and GM overrides are absent.
        if (!Enabled()) return {};
        return {{"coa",rbac::RBAC_PERM_COMMAND_HELP,false,&Handle,Instructions}};
    }
    static bool Handle(ChatHandler* h, char const* args)
    {
        if (!h || !h->GetSession() || !Enabled()) return false;
        Player* p = h->GetSession()->GetPlayer();
        if (!p) return false;
        bool zh = Chinese(h->GetSession());
        auto cmd = bb::Parse(args ? args : "");
        if (cmd == bb::Command::Help || cmd == bb::Command::Invalid) return Help(h);
        if (cmd == bb::Command::Inspect) return Inspect(h,p);
        if (!Carrier(p)) return Tell(h,zh ? "需用自己的 60 级或以上战士。" : "COA: requires your own level 60+ Warrior.");
        if (!Verified.load()) return Tell(h,zh ? "角色表预检未通过。请在停服时核对迁移并重启。" :
            "COA: storage unavailable; verify migration and restart.");
        auto s = p->Variables.GetValue<bb::Session>(StateKey);
        bb::Advance(s,OnlineNow());
        if (cmd == bb::Command::Status) { Report(h,s); return true; }
        if (auto id = bb::Action(cmd))
            return Use(h,p,s,id);
        bool safe = Ready(p) && !p->IsInCombat();
        if (!safe) return Tell(h,zh ? "当前无法改动，请脱战后再试。" : "COA: change build only while free and out of combat.");
        if (!s.profile.revision)
        {
            if (cmd != bb::Command::EnrollElder && cmd != bb::Command::EnrollFury)
                return Tell(h,zh ? "请先选择专精。输入 .coa help 查看。" : "COA: choose a build first.");
            auto owner = Identify(p);
            if (Fetch(owner,s.profile)) return Tell(h,zh ? "已有角色档，请先重新登录。" : "COA: existing save. Re-login before changing it.");
            auto spec = cmd == bb::Command::EnrollElder ? bb::Ancestry : bb::Brutality;
            std::string insert = bb::Sql::Join(owner,spec);
            if (insert.empty()) return Tell(h,zh ? "无法核实当前角色。" : "COA: invalid owner.");
            CharacterDatabase.DirectExecute(insert.c_str());
            if (!Fetch(owner,s.profile) || s.profile.revision != 1 || s.profile.spec != spec)
                return Tell(h,zh ? "未能确认加入，请核对迁移并重登。" : "COA: enrollment unconfirmed. Check migration and relog.");
            s.clock = OnlineNow();
            p->Variables.Set(StateKey,s);
        }
        else
        {
            if (!bb::Configure(s,cmd,safe,RealNow())) return Tell(h,zh ? "专精不符或尚在冷却。" : "COA: wrong build or cooldown.");
            if (!Save(p,s)) return Tell(h,zh ? "存档失败，请核对数据库并重登。" : "COA: save failed. Check migration and relog.");
        }
        Report(h,s);
        return true;
    }
};
}

void AddSC_coa_legion_barbarian()
{
    new BarbarianBoot();
    new BarbarianPlayer();
    new BarbarianCommands();
}
