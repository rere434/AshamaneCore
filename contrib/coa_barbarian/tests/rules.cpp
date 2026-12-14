// SPDX-License-Identifier: GPL-2.0-or-later
#include "CoaBarbarianStore.h"
#include <iostream>
#include <cstdlib>
#include <vector>
#include <string>

using namespace CoaBarbarian;
static unsigned checks = 0;
#define REQUIRE(x) do { ++checks; if (!(x)) { std::cerr << "FAIL " << __LINE__ << ": " << #x << '\n'; return 1; } } while (0)

static Session build(u32 spec, u32 talent = 0, u32 energy = Cap)
{
    Session s;
    s.profile.spec = spec;
    s.profile.revision = 1;
    s.profile.energy = energy;
    if (spec == Ancestry) s.profile.elderTalent = talent;
    else s.profile.furyTalent = talent;
    return s;
}

int main()
{
    for (auto const& bad : {"strike 42", "JOIN brutality", "join", "join 12", "talent 92083",
             "beheader", "horn;delete", "horn ", "cast 573228", "account 2", "leave\n"})
        REQUIRE(Parse(bad) == Command::Invalid);
    REQUIRE(Action(Parse("strike")) == Strike && Action(Parse("decapitate")) == Decapitate);
    REQUIRE(Action(Parse("horn")) == Ramhorn && Parse("") == Command::Status);
    Request cut{Decapitate,10000,30,100,true,true,false};
    Outcome hit{true,false,false,1000};
    Session inactive;
    REQUIRE(Check(inactive,cut) == Denied::Identity);
    REQUIRE(!Configure(inactive,Command::EnrollFury,false,10000));
    REQUIRE(Configure(inactive,Parse("join brutality"),true,10000));
    REQUIRE(!Configure(inactive,Command::PickFill,true,10000));
    REQUIRE(Configure(inactive,Parse("talent beheader"),true,10000));
    for (u32 hp : {0u,30u,34u,35u,36u,50u,100u,101u})
    {
        Request v = cut; v.hp = hp;
        REQUIRE((Check(inactive,v) == Denied::None) == (hp && hp < 35));
    }
    for (u64 max = 1; max < 159; ++max)
        for (u64 hp = 1; hp <= max; ++hp)
            REQUIRE(Below35(hp,max) == (hp * 100 < 35 * max));
    REQUIRE(Below35(1,~u64(0)) && !Below35(~u64(0),~u64(0)));
    REQUIRE(Additional(200) == 55 && Additional(1) == 0);
    for (u32 n = 0; n <= Cap; ++n)
        for (bool landed : {false,true}) for (bool controlled : {false,true})
        {
            Session s = build(Brutality,Beheader,n);
            auto out = Resolve(s,cut,{landed,false,controlled,1000});
            REQUIRE((out.code == Denied::None) == (n >= 45));
            u32 extra = landed && n >= 45 ? (n - 45) / 2 : 0;
            REQUIRE(out.bonus == extra);
            REQUIRE(s.profile.energy == (n >= 45 ? n - 45 - extra : n));
            REQUIRE(out.raw == (n >= 45 && landed ? 1000 + (controlled ? 0 : extra * 10) : 0));
            REQUIRE(Valid(s.profile));
        }
    auto execute = Resolve(inactive,cut,hit);
    REQUIRE(execute.spent == 72 && inactive.profile.energy == 28 && execute.raw == 1270);
    REQUIRE(Resolve(inactive,cut,hit).code == Denied::Busy);
    REQUIRE(!ConfirmKill(inactive,execute,false) && inactive.profile.energy == 28);
    REQUIRE(!ConfirmKill(inactive,execute,true));
    auto killer = build(Brutality,Beheader);
    auto result = Resolve(killer,cut,hit);
    REQUIRE(ConfirmKill(killer,result,true) && killer.profile.energy == 100);
    REQUIRE(!ConfirmKill(killer,result,true));
    // Outcome.base above is a completed skill base. Here start with raw host rolls.
    static_assert(Decapitate == 573228, "Re-check rank before changing its formula");
    REQUIRE(DecapitateBase(1000,1.f) == 2476);
    REQUIRE(DecapitateBase(1000,0.5f) == 2338);
    REQUIRE(DecapitateBase(1000,1.25f) == 2545);
    REQUIRE(DecapitateBase(1,1.f) == 278);
    REQUIRE(DecapitateBase(0,1.f) == 0 && DecapitateBase(1,-1.f) == 0);
    REQUIRE(DecapitateBase(1000,std::numeric_limits<float>::quiet_NaN()) == 0);
    REQUIRE(DecapitateBase(1000,std::numeric_limits<float>::infinity()) == 0);
    REQUIRE(DecapitateBase(0xffffffffu,1.f) == 0);
    for (u32 roll : {1u,3u,9u,137u,1000u,1031u,85097u})
        for (u32 energy=45; energy<=Cap; ++energy)
        {
            auto f=build(Brutality,0,energy);
            auto x=Resolve(f,cut,{true,false,false,DecapitateBase(roll,1.f)});
            auto extra=(energy-45)/2;
            REQUIRE(x.raw == (roll*11/5+276)*(100+extra)/100);
            REQUIRE(x.spent == 45 + extra && f.profile.energy == energy - x.spent);
            REQUIRE(!x.pendingRelentless && !x.refundOnKill);
        }
    Request common{Strike,10000,80,100,true,true,false};
    auto fighter = build(Brutality,Relentless,50);
    auto critical = Resolve(fighter,common,{true,true,false,500});
    REQUIRE(critical.raw == 500 && fighter.profile.energy == 15 && critical.pendingRelentless);
    REQUIRE(ConfirmRelentless(fighter,critical,1) && fighter.profile.energy == 25);
    REQUIRE(!ConfirmRelentless(fighter,critical,500) && fighter.profile.energy == 25);
    auto absorbed = build(Brutality,Relentless,50);
    auto blocked = Resolve(absorbed,common,{true,true,false,500});
    REQUIRE(!ConfirmRelentless(absorbed,blocked,0) && absorbed.profile.energy == 15);
    REQUIRE(!ConfirmRelentless(absorbed,blocked,1) && absorbed.profile.energy == 15);
    for (u32 energy=35; energy<=Cap; ++energy)
        for (bool crit : {false,true}) for (bool landed : {false,true}) for (u32 dealt : {0u,1u,500u})
        {
            auto f = build(Brutality,Relentless,energy);
            auto r = Resolve(f,common,{landed,crit,false,500});
            bool qualifies = landed && crit && dealt != 0;
            REQUIRE(f.profile.energy == energy - 35);
            REQUIRE(ConfirmRelentless(f,r,dealt) == qualifies);
            REQUIRE(f.profile.energy == energy - 35 + (qualifies ? 10 : 0));
            REQUIRE(!ConfirmRelentless(f,r,dealt));
        }
    auto noncrit = build(Brutality,Relentless,50);
    REQUIRE(Resolve(noncrit,common,hit).spent == 35 && noncrit.profile.energy == 15);
    REQUIRE(StrikeBase(379.f,3600) == 590 && StrikeBase(379.f,2200) == 360);
    REQUIRE(StrikeBase(-2.f,1000) == 0 && StrikeBase(1000.f,0) == 0);
    auto novice = build(Ancestry);
    Request horn{Ramhorn,10000,0,0,true,false,false};
    REQUIRE(Check(novice,cut) == Denied::Spec);
    REQUIRE(Resolve(novice,horn,{}).cooldown == 120000);
    REQUIRE(Check(killer,horn) == Denied::Busy);
    REQUIRE(Check(build(Brutality),horn) == Denied::Spec);
    auto elder = build(Ancestry,FillLevel);
    for (auto const tick : {1999u,2000u,5999u,6001u,7999u,8000u,10000u,15000u})
    {
        Advance(elder,tick);
        REQUIRE(elder.profile.cups == std::min(5u,tick/2000));
    }
    auto before = elder.profile;
    horn.triggered = true;
    REQUIRE(Resolve(elder,horn,{}).code == Denied::Unsupported && elder.profile == before);
    horn.triggered = false;
    auto cast = Resolve(elder,horn,{});
    REQUIRE(cast.cooldown == 60000 && cast.consumed == 5 && elder.profile.cups == 0);
    REQUIRE(elder.enragedUntil == 18000 && elder.profile.hornReady == 70000);
    Advance(elder,16600); common.wall = 11600;
    REQUIRE(Resolve(elder,common,hit).gcd == 1050);
    auto guard = elder.profile;
    common.wall = 12580;
    REQUIRE(Resolve(elder,common,hit).code == Denied::Busy && elder.profile == guard);
    common.wall = 12700;
    REQUIRE(Check(elder,common) == Denied::None);
    horn.wall = 69999;
    REQUIRE(Check(elder,horn) == Denied::Cooldown);
    horn.wall = 70000;
    REQUIRE(Check(elder,horn) == Denied::None);
    Advance(elder,18000);
    REQUIRE(elder.profile.cups == 1);
    REQUIRE(Resolve(elder,common,hit).gcd == 1500);
    REQUIRE(Configure(elder,Parse("talent clear"),true,15000));
    REQUIRE(!elder.profile.cupPart && !elder.profile.cups && !elder.profile.elderTalent);
    REQUIRE(!Configure(elder,Command::PickBeheader,true,15000));
    REQUIRE(Configure(elder,Command::PickFill,true,15000));
    Advance(elder,22050);
    REQUIRE(elder.profile.cups == 2);
    REQUIRE(Configure(elder,Command::EnrollFury,true,15000));
    REQUIRE(Configure(elder,Command::PickBeheader,true,15000));
    REQUIRE(!elder.profile.cups && !elder.profile.cupPart && elder.profile.hornReady == 70000);
    REQUIRE(Configure(elder,Command::Retire,true,15000) && !elder.profile.spec);
    auto stopped = elder.profile; Advance(elder,32000);
    REQUIRE(elder.profile == stopped);
    REQUIRE(Configure(elder,Command::EnrollElder,true,35000) && HasCup(elder.profile));
    REQUIRE(elder.profile.hornReady == 70000 && elder.profile.furyTalent == Beheader);
    auto clock = build(Ancestry,FillLevel,0);
    Advance(clock,153); REQUIRE(clock.profile.energy == 1 && clock.profile.energyPart == 53);
    auto stepped = clock.profile;
    Advance(clock,52); REQUIRE(clock.profile == stepped);
    Advance(clock,~u64(0)); REQUIRE(clock.profile.cups == 5 && clock.profile.energy == 100);
    auto invalid = build(Brutality);
    invalid.profile.cups = 2; REQUIRE(!Valid(invalid.profile));
    invalid.profile.cups = 0; invalid.profile.energy = 101; REQUIRE(!Valid(invalid.profile));
    invalid.profile.energy = 100; invalid.profile.spec = 12; REQUIRE(!Valid(invalid.profile));
    REQUIRE(Sql::Join({3,1},12).empty() && Sql::Join({0,1},Brutality).empty());
    REQUIRE(Sql::Update({3,1},invalid.profile).empty());
    REQUIRE(Sql::Read({3,1}).find("account_id=1") != std::string::npos);
    REQUIRE(Sql::Update({3,1},elder.profile).find("AND revision=1") != std::string::npos);
    std::cout << "PASS COA Barbarian: " << checks << " checks (decision model, not server login)\n";
}
