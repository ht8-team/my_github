#pragma once
#include <array>

namespace mygh::appearance {
// Indices are stored in local preferences. Append new entries without reordering.
// All colors are sRGB, 0xRRGGBB. Keep white-on-action and link-on-paper separate.
struct Style {
    const char* name;
    unsigned action,link,nightLink,bar;
};
inline constexpr std::array styles{
    Style{"经典",0x0969da,0x1055b7,0x91bfff,0x24292f},
    Style{"海湾",0x006b99,0x005c87,0x79d3ff,0x103448},
    Style{"青瓷",0x00736f,0x00635e,0x6eddd1,0x133b3c},
    Style{"松林",0x176b43,0x11603b,0x85dfaa,0x18372c},
    Style{"橄榄",0x52691c,0x485b17,0xc6db83,0x303823},
    Style{"琥珀",0x935700,0x804b00,0xffcd73,0x42321e},
    Style{"日落",0xad490d,0x993f09,0xffac79,0x462b22},
    Style{"朱砂",0xb23136,0x9f242c,0xff9b94,0x43232b},
    Style{"玫瑰",0xab285b,0x96224e,0xffa2c5,0x402334},
    Style{"莓果",0x93288a,0x822078,0xf4a7eb,0x3e2441},
    Style{"紫藤",0x7341bf,0x6133a7,0xc9acff,0x33294b},
    Style{"靛蓝",0x494fc0,0x393fa6,0xaeb5ff,0x272d50},
    Style{"咖啡",0x815139,0x70412e,0xe6b899,0x382b26},
    Style{"石板",0x485d75,0x384f67,0xb0c9e5,0x263444},
    Style{"墨色",0x404040,0x303030,0xe5e5e5,0x202020}
};
constexpr unsigned blend(unsigned a,unsigned b,unsigned percent) {
    unsigned color=0;
    for(int shift:{0,8,16})
        color|=((((a>>shift)&255)*(100-percent)+((b>>shift)&255)*percent)/100)<<shift;
    return color;
}
struct Colors {unsigned canvas,paper,link,selection,action,bar;};
constexpr Colors colors(int id,bool night) {
    const auto& s=styles.at(id);
    if(!id)return {night?0x0d1117u:0xf3f6fbu,night?0x161d27u:0xffffffu,
        night?s.nightLink:s.link,night?0x1a3354u:0xdbeafeu,s.action,s.bar};
    return {night?blend(0x0c0d0f,s.bar,30):blend(0xffffff,s.action,6),
            night?blend(0x181a1e,s.bar,39):blend(0xffffff,s.action,1),
            night?s.nightLink:s.link,
            night?blend(s.bar,s.nightLink,10):blend(0xffffff,s.action,13),s.action,s.bar};
}
}
