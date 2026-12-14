// SPDX-License-Identifier: GPL-2.0-or-later
// Compile the actual Custom loader and COA handlers against a deliberately small host fixture.
// No packet parser, simulation of a connected client, game DB2, or actual engine combat here.
#include "host_fixture.h"
#include "coa_barbarian.cpp"
static unsigned existing=0;
void AddSC_custom_npcs() { ++existing; }
void AddSC_module_dkskip() { ++existing; }
#include "custom_script_loader.cpp"

static void call(Player& p, char const* input)
{
    ChatHandler h(p.GetSession());
    auto command = commands->GetCommands();
    VERIFY(command.size()==1);
    VERIFY(command[0].handler(&h,input));
}

static bb::Profile current(Player& p)
{
    return p.Variables.GetValue<bb::Session>(StateKey).profile;
}
static void select(Player& p,Creature& e) { p.selected=p.victim=&e; }
static bool says(Player& p,std::string const& str)
{
    return !p.session.messages.empty() && p.session.messages.back().find(str)!=std::string::npos;
}

static void run(bool schema)
{
    AddCustomScripts();
    VERIFY(boot && hooks && commands && existing==2);
    auto& sql=CharacterDatabase;
    Player plain(10);
    boot->OnStartup(); hooks->OnLogin(&plain,false);
    VERIFY(commands->GetCommands().empty() && sql.reads==0 && sql.writes==0);
    settings.enabled=true;
    boot->OnStartup();
    auto table=commands->GetCommands();
    VERIFY(table.size()==1 && std::string(table[0].name)=="coa");
    VERIFY(!table[0].console && table[0].permission==507);
    ChatHandler cli(nullptr);
    VERIFY(!table[0].handler(&cli,"join brutality"));
    hooks->OnLogin(&plain,false); call(plain,"check");
    if (!schema)
    {
        VERIFY(!Verified.load() && says(plain,"Characters OFF"));
        call(plain,"join brutality"); call(plain,"horn");
        hooks->OnSave(&plain); hooks->OnLogout(&plain);
        VERIFY(sql.reads==1 && sql.writes==0 && faults==1);
        std::cout << "Failed preflight: one metadata read, ZERO profile reads/writes.\n";
        return;
    }
    VERIFY(Verified.load() && says(plain,"Characters OK"));
    VERIFY(says(plain,"Active NO"));
    call(plain,"strike"); call(plain,"horn"); call(plain,"status");
    call(plain,"join 12"); call(plain,"talent 705222"); call(plain,"decapitate 999999");
    hooks->OnSave(&plain); hooks->OnLogout(&plain);
    Player dh(8),low(9);
    dh.klass=CLASS_DEMON_HUNTER; low.level=59;
    for (auto* who : {&dh,&low})
    {
        hooks->OnLogin(who,false); call(*who,"join brutality"); call(*who,"horn");
        VERIFY(!who->Variables.Exist(StateKey));
    }
    VERIFY(sql.writes==0 && !plain.Variables.Exist(StateKey));
    Player p(10);
    p.session.locale=LOCALE_zhCN;
    hooks->OnLogin(&p,false);
    call(p,"help"); VERIFY(says(p,"查资源"));
    p.combat=true; call(p,"join brutality"); VERIFY(sql.writes==0);
    p.combat=false; call(p,"join brutality"); call(p,"talent beheader");
    VERIFY(current(p).spec==31 && current(p).furyTalent==705222 && current(p).revision==2);
    call(p,"check"); VERIFY(says(p,"已加入 YES"));
    p.combat=true;
    auto saved=current(p);
    settings.enabled=false;
    ChatHandler pChat(&p.session);
    VERIFY(!table[0].handler(&pChat,"decapitate"));
    hooks->OnSave(&p);
    VERIFY(current(p)==saved);
    settings.enabled=true;
    call(p,"leave"); call(p,"join ancestry"); call(p,"talent clear");
    VERIFY(current(p).revision==2);
    Player foreign(10); foreign.session.account=18;
    hooks->OnLogin(&foreign,false); call(foreign,"join brutality");
    VERIFY(!foreign.Variables.Exist(StateKey));
    Creature e,distractor;
    select(p,e);
    auto baseline=current(p);
    auto neg=[&](){
        auto writes=sql.writes; call(p,"decapitate");
        VERIFY(current(p)==baseline && sql.writes==writes && p.damageCalls==0 &&
               p.cooldown.end==0 && p.logs==0 && !p.missed);
    };
    for (bool* x : {&p.bg,&p.arena,&p.charm,&p.vehicle,&p.mount,&p.flight,&p.stun,
                    &p.blocked,&p.casting,&p.pacified,&e.controlled,&e.ownerPlayer,&e.flight,
                    &e.evading,&spellStore.slam.positive})
    { *x=true; neg(); *x=false; }
    for (bool* x : {&p.armed,&p.face,&p.canUse,&p.alive,&p.world,&p.lawful,&p.visible,
                    &p.los,&p.melee,&e.sameMap,&e.alive,&e.world,&e.creature,&spellStore.present})
    { *x=false; neg(); *x=true; }
    for (auto* x : {&spellStore.slam.DmgClass,&spellStore.slam.school,
                    &spellStore.slam.StartRecoveryCategory,&spellStore.slam.StartRecoveryTime})
    { auto was=*x; *x=0; neg(); *x=was; }
    p.selected=nullptr; neg(); p.selected=&distractor; neg(); p.selected=&e;
    e.hp=35000; neg(); e.hp=50000; neg(); e.hp=30000;
    p.normalizedMain=0; neg(); p.normalizedMain=1000;
    p.mainHandPct=-1.0f; neg(); p.mainHandPct=1.0f;
    VERIFY(p.normalizedRolls==2); p.normalizedRolls=0;
    p.cooldown.end=wallTime+1500; call(p,"decapitate"); VERIFY(current(p)==baseline);
    elapse(1500);
    call(p,"decapitate");
    VERIFY(current(p).energy==28 && p.damageCalls==1 && e.hp==26856 && p.raw==3144);
    VERIFY(p.normalizedRolls==1);
    call(p,"strike"); call(p,"decapitate");
    VERIFY(p.damageCalls==1 && current(p).energy==28);
    hooks->OnLogout(&p); VERIFY(!p.Variables.Exist(StateKey));
    elapse(90000); // offline time should clear the lock but must not restore energy
    Player relog(10);
    hooks->OnLogin(&relog,false); select(relog,e);
    VERIFY(current(relog).energy==28 && current(relog).furyTalent==705222);
    call(relog,"strike"); VERIFY(!relog.damageCalls);
    elapse(1000);
    call(relog,"strike"); VERIFY(relog.raw==590 && current(relog).energy==3);
    elapse(10000);
    relog.result=SPELL_MISS_DODGE; call(relog,"decapitate");
    VERIFY(relog.missed==1 && relog.damageCalls==1 && current(relog).energy==55);
    elapse(10000);
    relog.result=SPELL_MISS_IMMUNE; call(relog,"decapitate");
    VERIFY(relog.missed==2 && relog.damageCalls==1 && current(relog).energy==55);
    elapse(10000);
    relog.result=SPELL_MISS_NONE; relog.mitigated=9999; e.hp=1; call(relog,"decapitate");
    VERIFY(e.alive && current(relog).energy==28);
    elapse(10000);
    relog.mitigated=0; relog.otherKill=true; call(relog,"decapitate");
    VERIFY(!e.alive && current(relog).energy==28);
    hooks->OnCreatureKill(&relog,&e);
    VERIFY(current(relog).energy==28);
    elapse(10000);
    relog.otherKill=false; e.alive=true; e.hp=1; call(relog,"decapitate");
    VERIFY(!e.alive && current(relog).energy==100);
    e.alive=true; e.hp=30000;
    elapse(1500); relog.mainHandPct=0.5f;
    call(relog,"decapitate");
    VERIFY(relog.raw==2969 && current(relog).energy==28 && e.hp==27031);
    relog.mainHandPct=1.f; elapse(10000);
    call(relog,"talent relentless");
    relog.critical=true; call(relog,"strike"); VERIFY(current(relog).energy==75);
    elapse(10000);
    auto priorHp=e.hp; auto priorCalls=relog.damageCalls;
    relog.mitigated=1180; call(relog,"strike");
    VERIFY(e.hp==priorHp && current(relog).energy==65 && relog.damageCalls==priorCalls+1);
    elapse(10000); relog.mitigated=1179; call(relog,"strike");
    VERIFY(e.hp==priorHp-1 && current(relog).energy==75 && relog.damageCalls==priorCalls+2);
    elapse(10000); relog.mitigated=0; relog.lateVeto=true; call(relog,"strike");
    VERIFY(e.hp==priorHp-1 && current(relog).energy==65 && relog.damageCalls==priorCalls+3);
    elapse(10000); relog.lateVeto=false; relog.failCredit=true; call(relog,"strike");
    VERIFY(!relog.Variables.Exist(StateKey) && relog.damageCalls==priorCalls+4 && faults==1);
    relog.failCredit=false; sql.failUpdate=false;
    hooks->OnLogin(&relog,false);
    VERIFY(current(relog).energy==65);
    call(relog,"strike"); VERIFY(relog.damageCalls==priorCalls+4);
    elapse(3500);
    call(relog,"join ancestry"); call(relog,"talent fill");
    VERIFY(current(relog).elderTalent==92083 && current(relog).furyTalent==300505);
    elapse(1999); hooks->OnSave(&relog);
    VERIFY(current(relog).cups==0 && current(relog).cupPart==1999);
    elapse(4002); hooks->OnSave(&relog);
    VERIFY(current(relog).cups==3 && current(relog).cupPart==1);
    elapse(3999); call(relog,"horn");
    auto ready=current(relog).hornReady;
    VERIFY(ready==wallTime+60000 && current(relog).cups==0);
    elapse(1600); call(relog,"strike");
    VERIFY(current(relog).energy==65 && relog.cooldown.end==wallTime+1050);
    auto total=relog.damageCalls; elapse(980); call(relog,"strike");
    VERIFY(relog.damageCalls==total);
    elapse(120); call(relog,"strike"); VERIFY(relog.damageCalls==total+1);
    elapse(1600); call(relog,"talent clear");
    VERIFY(!current(relog).cups && !current(relog).cupPart);
    call(relog,"leave"); VERIFY(!current(relog).spec);
    call(relog,"join ancestry"); call(relog,"horn");
    VERIFY(current(relog).hornReady==ready);
    hooks->OnLogout(&relog);
    Player last(10);
    hooks->OnLogin(&last,false);
    VERIFY(current(last).hornReady==ready && !current(last).elderTalent && current(last).spec==33);
    call(last,"horn"); VERIFY(says(last,"cooling down"));
    elapse(15000);
    select(last,e); sql.failUpdate=true;
    call(last,"strike");
    VERIFY(!last.damageCalls && !last.Variables.Exist(StateKey) && faults==2);
    sql.failUpdate=false;
    hooks->OnLogin(&last,false);
    VERIFY(current(last).spec==33);
    sql.execute("UPDATE coa_legion_barbarian SET revision=revision+1 WHERE guid=10");
    elapse(20000);
    call(last,"strike");
    VERIFY(!last.damageCalls && !last.Variables.Exist(StateKey) && faults==3);
    // A stale writer cannot reset a saved lockout or claim an active guest profile.
    call(last,"join brutality");
    VERIFY(!last.Variables.Exist(StateKey));
    auto r=sql.Query("SELECT class,account FROM characters WHERE guid=10");
    VERIFY(r && r->Fetch()[0].v==1 && r->Fetch()[1].v==17);
    std::cout << "Identity isolation, actor/target/template vetoes, costs, kill attribution, cooldowns, reconnect, failed writes: PASS\n";
}

int main(int argc, char** argv)
{
    if (argc != 5) return 2;
    std::string base=std::string("--basedir=")+argv[1],data=std::string("--datadir=")+argv[2],tmp=std::string("--tmpdir=")+argv[2];
    char app[]="coa_adapter",no[]="--no-defaults",local[]="--skip-networking",small[]="--innodb-buffer-pool-size=32M";
    char* flags[]={app,no,&base[0],&data[0],&tmp[0],local,small,nullptr};
    VERIFY(!mysql_server_init(7,flags,nullptr));
    auto db=mysql_init(nullptr);
    VERIFY(db && !mysql_options(db,MYSQL_OPT_USE_EMBEDDED_CONNECTION,nullptr));
    VERIFY(mysql_real_connect(db,nullptr,nullptr,nullptr,argv[3],0,nullptr,0));
    CharacterDatabase.db=db;
    run(std::string(argv[4])=="present");
    delete commands; delete hooks; delete boot;
    mysql_close(db); mysql_server_end();
    std::cout << "PASS adapter " << argv[4] << ": " << assertions << " assertions; host doubles + real SQL, not game login\n";
}
