// GitHub-inspired light and dark palettes for the portable token ranges.
namespace syntax {
using namespace mygh::diff_syntax;
COLORREF color(Tone tone) {
    switch(tone) {
        case Tone::Keyword:return dark?RGB(255,151,146):RGB(176,29,55);
        case Tone::Literal:return dark?RGB(138,200,255):RGB(0,83,177);
        case Tone::Quoted:return dark?RGB(255,188,128):RGB(3,47,98);
        case Tone::Call:return dark?RGB(212,179,255):RGB(105,55,181);
        default:return dark?RGB(177,190,203):RGB(82,96,111);
    }
}
}
