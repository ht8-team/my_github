namespace fmt=mygh::formatting;
template<class T>
std::wstring displayCount(T value) {
    return wide(fmt::number(std::to_string(value),preferences.formats.number));
}
std::wstring displayDecimal(double value) {
    return wide(fmt::hundredths(value,preferences.formats.number));
}

std::wstring formatTimestamp(__time64_t stamp,bool includeTime) {
    std::tm local{};
    if(stamp<0 || stamp>32503679999LL || _localtime64_s(&local,&stamp)!=0)return L"时间未知";
    const auto& formats=preferences.formats;
    auto result=fmt::date(local,formats.date);
    if(includeTime)result+=" "+fmt::timeOfDay(local,formats.time);
    return wide(result);
}
std::wstring commitTime(const Json& row,bool includeTime=true) {
    return formatTimestamp(row.value("time",-1LL),includeTime);
}
std::wstring relativeTimestamp(long long stamp,long long now) {
    if(stamp<0 || stamp>32503679999LL)return L"时间未知";
    auto seconds=now-stamp;
    if(preferences.absolute || seconds < -60)return formatTimestamp(stamp,true);
    if(seconds<60)return L"刚刚";
    if(seconds<3600)return displayCount(seconds/60)+L" 分钟前";
    if(seconds<86400)return displayCount(seconds/3600)+L" 小时前";
    if(seconds<7*86400)return displayCount(seconds/86400)+L" 天前";
    return formatTimestamp(stamp,false);
}
std::wstring relativeTime(const Json& row,long long now=std::time(nullptr)) {
    return relativeTimestamp(row.value("time",-1LL),now);
}
long long historyTimestamp(const Json& row) {
    auto author=row.value("authoredAt",-1LL);
    return author>=0 && author<=32503679999LL?author:row.value("time",-1LL);
}
std::wstring historyTime(const Json& row) {
    return relativeTimestamp(historyTimestamp(row),std::time(nullptr));
}
std::wstring historyDate(const Json& row) {
    return formatTimestamp(historyTimestamp(row),false);
}
std::wstring subjectLabel(std::wstring value) {
    if(value.find_first_not_of(L" \t\r\n")==value.npos)return L"无提交说明";
    return value;
}
std::wstring historySubject(const Json& row) {
    return subjectLabel(wide(row.value("title","")));
}
