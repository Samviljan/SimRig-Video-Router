// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Samviljan
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <iostream>
#include "../src/simhub_bridge.h"
using namespace svr::bridge;
int main(){
    assert(parse("STATUS")->kind==Kind::Status);
    assert(parse("START")->kind==Kind::Start);
    assert(parse("STOP")->kind==Kind::Stop);
    assert(parse("SHOW")->kind==Kind::Show);
    assert(parse("RELOAD")->kind==Kind::Reload);
    assert(parse("OFFLINE")->kind==Kind::Offline);
    auto a=parse("GAME\t"+hex("LMU")+"\t"+hex("188")+"\t"+hex("Porsche 911 GT3 R"));
    auto b=parse("GAME\t"+hex("ACC")+"\t"+hex("188")+"\t"+hex("Porsche 911 GT3 R"));
    assert(a&&b&&a->vehicle.id=="188"&&a->vehicle.game=="LMU");
    assert(fileName(a->vehicle)!=fileName(b->vehicle));
    assert(fileName(a->vehicle)==fileName(Vehicle{"LMU","188","renamed"}));
    assert(fileName(a->vehicle)!=fileName(Vehicle{"LMU","189","Porsche 911 GT3 R"}));
    assert(profilePath("root",a->vehicle).parent_path()==std::filesystem::path("root")/"cars");
    assert(fileName(Vehicle{"../game","../../file","car"}).find('/')==std::string::npos);
    assert(!parse("EXEC\tcalc"));
    assert(!parse("GAME\t00\t31\t31"));
    assert(!parse("GAME\t4c4d55\tzz\t31"));
    assert(!parse("GAME\t4c4d55\t31\t31\textra"));
    assert(!parse(std::string(2049,'a')));
    assert(parse("GAME\t4c4d55\t\t")); // online but car not yet known
    assert(isIracing("iRacing")&&!isIracing("LMU"));
    LiveData data;data.accept(a->vehicle,1000);assert(data.get(7000));assert(!data.get(7001));
    data.clear();assert(!data.get(1000));
    Selection state;
    assert(state.shouldAttempt(identity(a->vehicle),1));state.attempted(1);
    assert(!state.shouldAttempt(identity(a->vehicle),4000));
    assert(state.shouldAttempt(identity(a->vehicle),5001));state.settle(identity(a->vehicle));
    assert(!state.shouldAttempt(identity(a->vehicle),6000));
    assert(state.shouldAttempt(identity(b->vehicle),6000));state.settle(identity(b->vehicle));
    assert(state.shouldAttempt(identity(a->vehicle),7000));
    std::cout<<"SimHub protocol, game/car identities and expiry tests passed.\n";
}
