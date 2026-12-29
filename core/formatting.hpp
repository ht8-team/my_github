#pragma once
#include <algorithm>
#include <array>
#include <charconv>
#include <ctime>
#include <string>
#include <string_view>

namespace mygh::formatting {
using Key=std::string_view;
inline constexpr std::array<Key,16> dates{
    "MMM d, yyyy","MMMM do, yyyy","MM/dd/yyyy","dd/MM/yyyy","dd-MM-yyyy","dd.MM.yyyy",
    "yyyy/MM/dd","yyyy-MM-dd","yyyy.MM.dd","MM/dd/yy","dd/MM/yy","dd-MM-yy","dd.MM.yy",
    "yy/MM/dd","yy-MM-dd","yy.MM.dd"};
inline constexpr std::array<Key,8> times{
    "HH:mm:ss","HH.mm.ss","HH:mm","HH.mm","h:mm:ss aaa","h.mm.ss aaa","h:mm aaa","h.mm aaa"};
inline constexpr std::array<Key,6> numbers{"0.0","0,0","#,##0.0","#.##0,0","# ##0.0","# ##0,0"};

struct Formats {
    std::string date="yyyy-MM-dd",time="HH:mm",number="0.0";
    bool operator==(const Formats&) const=default;
};
inline std::string pairDigits(int value) {
    return {char('0'+value/10),char('0'+value%10)};
}
inline std::string ordinal(int day) {
    if(day>=11 && day<=13)return "th";
    switch(day%10) {
        case 1:return "st";
        case 2:return "nd";
        case 3:return "rd";
        default:return "th";
    }
}
// Calendar conversion belongs to the platform. Only display the supplied
// local fields here, without changing the process locale or parsing user input.
inline std::string date(const std::tm& local,Key key) {
    constexpr std::array<Key,12> months{"January","February","March","April","May","June",
        "July","August","September","October","November","December"};
    if(unsigned(local.tm_mon)>=months.size() || local.tm_mday<1 || local.tm_mday>31)return {};
    auto year=std::to_string(local.tm_year+1900);
    if(key==dates[0] || key==dates[1]) {
        bool full=key==dates[1];
        auto name=months[local.tm_mon].substr(0,full?Key::npos:3);
        return std::string(name)+" "+std::to_string(local.tm_mday)+(full?ordinal(local.tm_mday):"")+", "+year;
    }
    if(key.size()==8)year=pairDigits((local.tm_year+1900)%100);
    auto month=pairDigits(local.tm_mon+1),day=pairDigits(local.tm_mday);
    if(key.starts_with("MM"))return month+"/"+day+"/"+year;
    if(key.starts_with("dd"))return day+key[2]+month+key[2]+year;
    auto sep=key.starts_with("yyyy/") || key.starts_with("yy/")?'/':key.find('.')!=Key::npos?'.':'-';
    return year+sep+month+sep+day;
}
inline std::string timeOfDay(const std::tm& local,Key key) {
    bool twelve=key.starts_with('h');
    char sep=key.find('.')==Key::npos?':':'.';
    auto result=twelve?std::to_string((local.tm_hour+11)%12+1):pairDigits(local.tm_hour);
    result+=sep+pairDigits(local.tm_min);
    if(key.find("ss")!=Key::npos)result+=sep+pairDigits(local.tm_sec);
    if(twelve)result+=local.tm_hour<12?" am":" pm";
    return result;
}
// The input is a plain signed decimal produced by to_chars or to_string.
// Leave identifiers and editable fields out of this presentation path.
inline std::string number(std::string digits,Key key) {
    auto end=digits.find('.');
    if(end!=digits.npos)digits[end]=key.ends_with(",0")?',':'.';
    else end=digits.size();
    if(key.starts_with('#') && key.size()>1) {
        const size_t start=digits.starts_with('-') || digits.starts_with('+')?1:0;
        while(end>start+3){end-=3;digits.insert(end,1,key[1]);}
    }
    return digits;
}
inline std::string hundredths(double value,Key key) {
    char buffer[64];
    auto [end,error]=std::to_chars(buffer,buffer+sizeof buffer,value,std::chars_format::fixed,2);
    if(error!=std::errc{})return {};
    return number(std::string(buffer,end),key);
}
}
