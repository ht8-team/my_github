namespace fmt=mygh::formatting;
template<class T>
std::wstring displayCount(T value) {
    return wide(fmt::number(std::to_string(value),preferences.formats.number));
}
std::wstring displayDecimal(double value) {
    return wide(fmt::hundredths(value,preferences.formats.number));
}

std::wstring commitTime(const Json& row,bool includeTime=true) {
    __time64_t stamp=row.value("time",-1LL);
    std::tm local{};
    if(stamp<0 || stamp>32503679999LL || _localtime64_s(&local,&stamp)!=0)return L"时间未知";
    const auto& formats=preferences.formats;
    auto result=fmt::date(local,formats.date);
    if(includeTime)result+=" "+fmt::timeOfDay(local,formats.time);
    return wide(result);
}
std::wstring relativeTime(const Json& row,long long now=std::time(nullptr)) {
    auto stamp=row.value("time",-1LL);
    if(stamp<0 || stamp>32503679999LL)return L"时间未知";
    auto seconds=now-stamp;
    if(preferences.absolute || seconds < -60)return commitTime(row);
    if(seconds<60)return L"刚刚";
    if(seconds<3600)return displayCount(seconds/60)+L" 分钟前";
    if(seconds<86400)return displayCount(seconds/3600)+L" 小时前";
    if(seconds<7*86400)return displayCount(seconds/86400)+L" 天前";
    return commitTime(row,false);
}
