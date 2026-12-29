#include "formatting.hpp"

int main() {
    using namespace mygh::formatting;
    std::tm sample{};
    sample.tm_year=117;sample.tm_mon=9;sample.tm_mday=19;
    sample.tm_hour=14;sample.tm_min=30;sample.tm_sec=45;
    constexpr std::array<Key,16> calendar{
        "Oct 19, 2017","October 19th, 2017","10/19/2017","19/10/2017","19-10-2017","19.10.2017",
        "2017/10/19","2017-10-19","2017.10.19","10/19/17","19/10/17","19-10-17","19.10.17",
        "17/10/19","17-10-19","17.10.19"};
    constexpr std::array<Key,8> clocks{"14:30:45","14.30.45","14:30","14.30",
        "2:30:45 pm","2.30.45 pm","2:30 pm","2.30 pm"};
    constexpr std::array<Key,6> decimal{"1234567.89","1234567,89","1,234,567.89","1.234.567,89","1 234 567.89","1 234 567,89"};
    for(size_t i=0;i<dates.size();++i)if(date(sample,dates[i])!=calendar[i])return 1;
    for(size_t i=0;i<times.size();++i)if(timeOfDay(sample,times[i])!=clocks[i])return 2;
    for(size_t i=0;i<numbers.size();++i)if(hundredths(1234567.89,numbers[i])!=decimal[i])return 3;
    sample.tm_year=104;sample.tm_mon=0;sample.tm_mday=2;sample.tm_hour=0;sample.tm_min=5;sample.tm_sec=0;
    if(date(sample,"yy/MM/dd")!="04/01/02" || date(sample,dates[1])!="January 2nd, 2004" ||
       timeOfDay(sample,times[4])!="12:05:00 am" || timeOfDay(sample,times[2])!="00:05")return 4;
    sample.tm_hour=12;
    if(timeOfDay(sample,times[7])!="12.05 pm")return 5;
    if(ordinal(1)!="st" || ordinal(21)!="st" || ordinal(22)!="nd" || ordinal(23)!="rd" ||
       ordinal(11)!="th" || ordinal(12)!="th" || ordinal(13)!="th" || ordinal(31)!="st")return 6;
    if(number("-123",numbers[2])!="-123" || number("-1234.00",numbers[3])!="-1.234,00" ||
       number("+1000",numbers[4])!="+1 000" || number("18446744073709551615",numbers[2])!="18,446,744,073,709,551,615" ||
       hundredths(0.0051,numbers[1])!="0,01" || hundredths(999.999,numbers[2])!="1,000.00")return 7;
}
