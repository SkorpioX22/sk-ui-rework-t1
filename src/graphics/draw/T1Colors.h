#pragma once
#include <cstdint>

namespace T1Dashboard
{
constexpr uint16_t rgb565(uint32_t rgb)
{
    return ((rgb >> 8) & 0xf800) | ((rgb >> 5) & 0x07e0) | ((rgb >> 3) & 31);
}

struct Colors {
    uint16_t background, ink, accent, warning, muted, panel;
};
constexpr Colors themes[] = {
    {0, rgb565(0xf4f5f6), rgb565(0xabebd6), rgb565(0xffc58b), rgb565(0xa2a7af), 0},
    {rgb565(0x081827), rgb565(0xf2f7f6), rgb565(0x67f1d3), rgb565(0xffad59), rgb565(0xa7bdcc), rgb565(0x19354a)},
    {rgb565(0xf4f8ed), rgb565(0x112436), rgb565(0x005958), rgb565(0xa0360b), rgb565(0x384d58), rgb565(0xd4e6e6)},
    {rgb565(0x140607), rgb565(0xffb18c), rgb565(0xff7150), rgb565(0xffd49e), rgb565(0xed826b), rgb565(0x40161b)}};

struct Paint {
    bool launcher = false;
    bool noFix = false;
    bool lowBattery = false;
    unsigned selection = 0;

    // A background can change even if the monochrome glyphs on that strip did not.
    bool changed(const Paint &old, unsigned row) const
    {
        if (row < 12 && (noFix != old.noFix || lowBattery != old.lowBattery))
            return true;
        if (launcher != old.launcher && row < 47 && row + 8 > 15)
            return true;
        auto overlaps = [row](unsigned y) { return y && row < y + 13 && row + 8 > y; };
        return selection != old.selection && (overlaps(selection) || overlaps(old.selection));
    }

    uint16_t pixel(const Colors &c, unsigned x, unsigned y, bool on) const
    {
        if (y < 12) {
            if (x >= 146 && x < 156 && y >= 3 && y < 8)
                return on ? (lowBattery ? c.warning : c.accent) : c.background;
            if (!on)
                return c.panel;
            if (x >= 145)
                return c.muted;
            if (x >= 96 && x < 114)
                return c.warning;
            if (x >= 56 && x < 73 && noFix)
                return c.warning;
            return x >= 39 && x < 96 ? c.accent : c.ink;
        }
        if (y >= 68)
            return on ? (x < 80 ? c.accent : c.muted) : c.panel;
        if (launcher && y >= 15 && y < 47 && x >= 16 && x < 144) {
            const unsigned local = (x - 16) % 47;
            if (on && local >= 27 && y >= 16 && y < 22)
                return c.warning;
            if (local < 34) {
                if (x >= 63 && x < 97)
                    return on ? c.background : c.accent;
                return on ? c.muted : c.panel;
            }
        }
        if (selection && y >= selection && y < selection + 13 && x >= 1 && x < 159)
            return on ? c.background : c.accent;
        return on ? (selection && y < 25 ? c.muted : c.ink) : c.background;
    }
};
Paint paint();
} // namespace T1Dashboard
