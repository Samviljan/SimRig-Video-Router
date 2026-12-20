// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Samviljan
#pragma once
#include <charconv>
#include <optional>
#include <string>
#include <string_view>
#include <vector>
namespace svr {
struct CarInfo { int id=-1; std::string name,path; };
inline std::string_view trim(std::string_view s){while(!s.empty()&&(s.front()==' '||s.front()=='\t'||s.front()=='\r'))s.remove_prefix(1);while(!s.empty()&&(s.back()==' '||s.back()=='\t'||s.back()=='\r'))s.remove_suffix(1);return s;}
inline int number(std::string_view s){s=trim(s);auto comment=s.find(" #");if(comment!=s.npos)s=trim(s.substr(0,comment));int x=-1;auto r=std::from_chars(s.data(),s.data()+s.size(),x);return r.ec==std::errc{}&&r.ptr==s.data()+s.size()?x:-1;}
inline std::string scalar(std::string_view s){s=trim(s);if(s.size()>=2&&((s.front()=='\''&&s.back()=='\'')||(s.front()=='"'&&s.back()=='"')))s=s.substr(1,s.size()-2);return std::string(s);}
// iRacing's session-info YAML is read selectively. Only DriverInfo's own Drivers list
// is considered; never match the spectated camera car or an unrelated CarIdx.
inline std::optional<CarInfo> parseCar(std::string_view yaml){
    struct Driver {int index=-1;CarInfo car;};std::vector<Driver> drivers;
    int driverIndex=-1, rootIndent=-1, driversIndent=-1, listIndent=-1;
    bool inRoot=false,inDrivers=false;size_t pos=0;
    while(pos<yaml.size()){
        auto end=yaml.find('\n',pos);if(end==yaml.npos)end=yaml.size();auto line=yaml.substr(pos,end-pos);pos=end<yaml.size()?end+1:end;
        int indent=0;while(!line.empty()&&line.front()==' '){line.remove_prefix(1);++indent;}line=trim(line);if(line.empty()||line.front()=='#')continue;
        if(!inRoot){if(line=="DriverInfo:"){inRoot=true;rootIndent=indent;}continue;}
        if(indent<=rootIndent)break;
        bool listItem=line=="-"||(line.size()>=2&&line[0]=='-'&&line[1]==' ');if(inDrivers&&!listItem&&indent<=driversIndent){inDrivers=false;listIndent=-1;}
        if(!inDrivers){auto colon=line.find(':');if(colon==line.npos)continue;auto key=trim(line.substr(0,colon)),value=trim(line.substr(colon+1));if(key=="DriverCarIdx")driverIndex=number(value);if(key=="Drivers"&&value.empty()){inDrivers=true;driversIndent=indent;listIndent=-1;}continue;}
        if(listItem){if(listIndent<0)listIndent=indent;if(indent!=listIndent)continue;drivers.emplace_back();line=trim(line.substr(line.size()==1?1:2));}
        else if(drivers.empty()||indent<=listIndent)continue;
        if(drivers.empty())continue;
        auto colon=line.find(':');if(colon==line.npos)continue;auto key=trim(line.substr(0,colon)),value=trim(line.substr(colon+1));auto&d=drivers.back();
        if(key=="CarIdx")d.index=number(value);else if(key=="CarID")d.car.id=number(value);else if(key=="CarScreenName")d.car.name=scalar(value);else if(key=="CarPath")d.car.path=scalar(value);
    }
    if(driverIndex<0)return {};
    for(auto&d:drivers)if(d.index==driverIndex&&d.car.id>=0){if(d.car.name.empty())d.car.name=d.car.path;return d.car;}
    return {};
}
}
