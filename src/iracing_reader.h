// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Samviljan
#pragma once
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <optional>
#include <string>
#include "car_info.h"
namespace svr {
// Minimal independently implemented reader of the public v2 shared-memory layout.
// First 24 bytes: version, status bits, tick rate, YAML update counter, byte count, byte offset.
struct IrSessionHeader {std::int32_t version,status,tickRate,update,length,offset;};
static_assert(sizeof(IrSessionHeader)==24,"SDK session header layout");
class IracingReader {
    std::optional<CarInfo> cached; IrSessionHeader previous{}; bool havePrevious=false; unsigned readsSinceParse=0;
    void reset(){cached.reset();havePrevious=false;readsSinceParse=0;}
public:
    enum class State {Offline,Retry,Online};
    struct Reading {State state;std::optional<CarInfo> car;};
    Reading poll(){
        HANDLE file=OpenFileMappingW(FILE_MAP_READ,FALSE,L"Local\\IRSDKMemMapFileName");if(!file){reset();return {State::Offline,{}};}
        const void* view=MapViewOfFile(file,FILE_MAP_READ,0,0,0);CloseHandle(file);if(!view){reset();return {State::Offline,{}};}
        struct Guard{const void* p;~Guard(){UnmapViewOfFile(p);}}guard{view};
        MEMORY_BASIC_INFORMATION mbi{};if(!VirtualQuery(view,&mbi,sizeof(mbi))||mbi.RegionSize<sizeof(IrSessionHeader)){reset();return {State::Offline,{}};}
        IrSessionHeader a{},b{};std::memcpy(&a,view,sizeof(a));
        if(a.version!=2||!(a.status&1)){reset();return {State::Offline,{}};}
        constexpr size_t maxYaml=8*1024*1024;
        if(a.offset<(int)sizeof(a)||a.length<=0||(size_t)a.length>maxYaml||(size_t)a.offset>mbi.RegionSize||(size_t)a.length>mbi.RegionSize-(size_t)a.offset)return {State::Retry,{}};
        if(havePrevious&&cached&&++readsSinceParse<10&&a.update==previous.update&&a.offset==previous.offset&&a.length==previous.length)return {State::Online,cached};
        std::string yaml((const char*)view+a.offset,(size_t)a.length);MemoryBarrier();std::memcpy(&b,view,sizeof(b));
        if(a.version!=b.version||a.update!=b.update||a.length!=b.length||a.offset!=b.offset||!(b.status&1))return {State::Retry,{}};
        if(auto end=yaml.find('\0');end!=std::string::npos)yaml.resize(end);
        cached=parseCar(yaml);previous=a;havePrevious=true;readsSinceParse=0;return {State::Online,cached};
    }
};
}
