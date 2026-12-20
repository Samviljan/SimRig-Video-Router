// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Samviljan
#pragma once
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace svr::bridge {
// Private, versioned protocol over WM_COPYDATA on the current Windows desktop.
// No file paths, executable names, shell commands or network requests are accepted.
constexpr std::uintptr_t MessageId = 0x53565231; // SVR1
constexpr std::uint32_t ReplyMagic = 0x53560000;
constexpr std::uint32_t Enabled = 1, Running = 2, Busy = 4, Detected = 8,
    ProfileActive = 16, AutoSelect = 32, TelemetryLive = 64, Rejected = 128;
constexpr std::size_t MaxPacket = 2048;
enum class Kind { Status, Start, AutoStart, Stop, Show, Reload, Online, Offline };
struct Vehicle {
    std::string game, id, model;
    bool operator==(const Vehicle& other) const {return game==other.game&&id==other.id;}
};
struct Command { Kind kind; Vehicle vehicle{}; };
inline int digit(char ch){
    if(ch>='0'&&ch<='9')return ch-'0';
    if(ch>='a'&&ch<='f')return ch-'a'+10;
    if(ch>='A'&&ch<='F')return ch-'A'+10;
    return -1;
}
inline std::string hex(std::string_view input){
    constexpr char chars[]="0123456789abcdef";
    std::string out;out.reserve(input.size()*2);
    for(unsigned char c:input){out.push_back(chars[c>>4]);out.push_back(chars[c&15]);}
    return out;
}
inline std::optional<std::string> unhex(std::string_view s,std::size_t limit){
    if(s.size()%2||s.size()/2>limit)return {};
    std::string out;out.reserve(s.size()/2);
    for(std::size_t i=0;i<s.size();i+=2){
        int a=digit(s[i]),b=digit(s[i+1]);if(a<0||b<0)return {};
        unsigned char c=static_cast<unsigned char>(a*16+b);
        if(c<32||c==127)return {}; // no NUL or control characters in identity fields
        out.push_back(static_cast<char>(c));
    }
    return out;
}
inline std::optional<Command> parse(std::string_view s){
    if(s.empty()||s.size()>MaxPacket)return {};
    if(s=="STATUS")return Command{Kind::Status};
    if(s=="START")return Command{Kind::Start};
    if(s=="AUTOSTART")return Command{Kind::AutoStart};
    if(s=="STOP")return Command{Kind::Stop};
    if(s=="SHOW")return Command{Kind::Show};
    if(s=="RELOAD")return Command{Kind::Reload};
    if(s=="OFFLINE")return Command{Kind::Offline};
    constexpr std::string_view prefix="GAME\t";
    if(s.substr(0,prefix.size())!=prefix)return {};
    s.remove_prefix(prefix.size());
    const auto a=s.find('\t');if(a==s.npos)return {};
    const auto b=s.find('\t',a+1);if(b==s.npos||s.find('\t',b+1)!=s.npos)return {};
    auto game=unhex(s.substr(0,a),128),id=unhex(s.substr(a+1,b-a-1),256),model=unhex(s.substr(b+1),256);
    if(!game||game->empty()||!id||!model)return {};
    return Command{Kind::Online,{*game,*id,*model}};
}
inline bool isIracing(std::string_view game){
    std::string k;
    for(char c:game)if(c>='A'&&c<='Z')k+=static_cast<char>(c-'A'+'a');else if(c!=' '&&c!='-')k+=c;
    return k=="iracing";
}
inline std::string identity(const Vehicle& v){return hex(v.game)+":"+hex(v.id);}
inline std::string fileName(const Vehicle& v){
    // Compact deterministic filesystem-safe key. The complete original IDs
    // are also saved and verified before loading/replacing a profile, so even
    // a hash collision cannot silently select another vehicle's profile.
    std::uint64_t h=14695981039346656037ull;
    for(unsigned char c:identity(v)){h^=c;h*=1099511628211ull;}
    constexpr char chars[]="0123456789abcdef";
    std::string key(16,'0');
    for(int i=15;i>=0;--i){key[static_cast<std::size_t>(i)]=chars[h&15];h>>=4;}
    return "simhub_"+key+".ini";
}
inline std::filesystem::path profilePath(const std::filesystem::path& root,const Vehicle& v){
    if(root.empty()||v.game.empty()||v.id.empty())return {};
    return root/L"cars"/fileName(v);
}
class LiveData{
    std::optional<Vehicle> value_;
    std::uint64_t last_=0;
public:
    void accept(const Vehicle& v,std::uint64_t now){value_=v;last_=now;}
    void clear(){value_.reset();}
    std::optional<Vehicle> get(std::uint64_t now) const{
        return value_&&now>=last_&&now-last_<=6000?value_:std::nullopt;
    }
};
// Separate selection state for game+car identities (including native iRacing).
class Selection{
    std::string key_;
    bool settled_=false;
    std::uint64_t retry_=0;
public:
    void reset(){key_.clear();settled_=false;retry_=0;}
    void observe(const std::string& key){if(key_!=key){reset();key_=key;}}
    bool shouldAttempt(const std::string& key,std::uint64_t now){observe(key);return !key.empty()&&!settled_&&now>=retry_;}
    void attempted(std::uint64_t now){retry_=now+5000;}
    void settle(const std::string& key){observe(key);settled_=!key.empty();}
    bool settled(const std::string& key) const{return !key.empty()&&key_==key&&settled_;}
};
}
