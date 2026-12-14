// SPDX-License-Identifier: GPL-2.0-or-later
// Emit the actual server SQL using synthetic owners, not a copy of its query text.
#include "CoaBarbarianStore.h"
#include <iostream>
using namespace CoaBarbarian;

int main()
{
    Owner main{4294967303ULL,17}, wrong{main.guid,18}, dh{8,17}, low{9,17};
    auto emit = [](char const* key, std::string const& sql) { std::cout << key << "\t" << sql << "\n"; };
    emit("probe",Sql::Probe());
    emit("join",Sql::Join(main,Brutality)); emit("other",Sql::Join(wrong,Brutality));
    emit("dh",Sql::Join(dh,Brutality)); emit("low",Sql::Join(low,Ancestry));
    emit("read",Sql::Read(main)); emit("foreign",Sql::Read(wrong));
    Session s;
    if (!Configure(s,Parse("join brutality"),true,1000) ||
        !Configure(s,Parse("talent beheader"),true,1000)) return 1;
    s.profile.revision = 1;
    Request cut{Decapitate,1000,30,100,true,true,false};
    if (Resolve(s,cut,{true,false,false,1000}).raw != 1270) return 2;
    emit("save",Sql::Update(main,s.profile)); emit("foreign_save",Sql::Update(wrong,s.profile));
    s.profile.revision++;
    if (!Configure(s,Parse("join ancestry"),true,3000) ||
        !Configure(s,Parse("talent fill"),true,3000)) return 3;
    Advance(s,10000);
    Request horn{Ramhorn,13000,0,0,true,false,false};
    if (Resolve(s,horn,{}).cooldown != 60000) return 4;
    Advance(s,14500); emit("elder",Sql::Update(main,s.profile));
    s.profile.revision++;
    if (!Configure(s,Parse("leave"),true,18000)) return 5;
    emit("leave",Sql::Update(main,s.profile));
}
