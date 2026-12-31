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
    {rgb565(0x140607), rgb565(0xffb18c), rgb565(0xff7150), rgb565(0xffd49e), rgb565(0xed826b), rgb565(0x40161b)},
    {rgb565(0x071925), rgb565(0xeafaff), rgb565(0x8adfff), rgb565(0xffbd77), rgb565(0x91b9cf), rgb565(0x14334a)},
    {rgb565(0x0c1b12), rgb565(0xf0faeb), rgb565(0x9ce899), rgb565(0xffb764), rgb565(0xa2c6a8), rgb565(0x203c2b)},
    {rgb565(0x170f03), rgb565(0xffe3ae), rgb565(0xffb52e), rgb565(0xff9365), rgb565(0xe6ae65), rgb565(0x3b2707)},
    {rgb565(0x171b12), rgb565(0xe8ebdc), rgb565(0xc8d49a), rgb565(0xffad6e), rgb565(0xbac49d), rgb565(0x303728)},
    {rgb565(0x031426), rgb565(0xe2f8ff), rgb565(0x00d9ff), rgb565(0xffad66), rgb565(0x83c2dc), rgb565(0x073348)},
    {rgb565(0x171125), rgb565(0xf4ecff), rgb565(0xc5a3ff), rgb565(0xffb379), rgb565(0xbda6dc), rgb565(0x352749)},
    {rgb565(0x201006), rgb565(0xffead3), rgb565(0xff914d), rgb565(0xffd56c), rgb565(0xe4ab87), rgb565(0x46210c)},
    {rgb565(0x000000), rgb565(0xffffff), rgb565(0xffffff), rgb565(0xffffff), rgb565(0xcccccc), rgb565(0x242424)},
    {rgb565(0x241018), rgb565(0xffedf2), rgb565(0xff9fbe), rgb565(0xffd18b), rgb565(0xe6adc1), rgb565(0x492235)},
    {rgb565(0x001407), rgb565(0xc2ffcf), rgb565(0x39ff72), rgb565(0xf1ff78), rgb565(0x74ca91), rgb565(0x00341a)}};

struct Paint {
    bool launcher = false;
    bool noFix = false;
    bool lowBattery = false;
    unsigned selection = 0;
    int shift = 0;
    bool splash = false;

    bool rowChanged(const Paint &old, unsigned y) const
    {
        if (splash != old.splash)
            return true;
        if (y < 12)
            return noFix != old.noFix || lowBattery != old.lowBattery;
        if (y >= 68)
            return false;
        if (shift != old.shift || (launcher != old.launcher && y >= 15 && y < 47))
            return true;
        auto selected = [y](unsigned top) { return top && y >= top && y < top + 13; };
        return selected(selection) != selected(old.selection) || (y < 25 && bool(selection) != bool(old.selection));
    }

    bool changed(const Paint &old, unsigned row) const
    {
        for (unsigned y = row; y < row + 8; ++y)
            if (rowChanged(old, y))
                return true;
        return false;
    }

    struct Window {
        unsigned x, y, width, height;
    };
    Window window(const Paint &old, unsigned row, const uint8_t *next, const uint8_t *last, bool full) const
    {
        if (full)
            return {0, row, 160, 8};
        unsigned left = 160, right = 0, bits = 0;
        for (unsigned x = 0; x < 160; ++x) {
            if (next[x] == last[x])
                continue;
            if (!bits)
                left = x;
            right = x + 1;
            bits |= next[x] ^ last[x];
        }
        // Include color-only changes, and translate moving content without losing erased edges.
        for (unsigned i = 0; i < 8; ++i) {
            const unsigned y = row + i;
            if (rowChanged(old, y) || (shift && y >= 12 && y < 68 && (bits & (1u << i)))) {
                bits |= 1u << i;
                left = 0;
                right = 160;
            }
        }
        if (!bits)
            return {};
        const unsigned top = __builtin_ctz(bits);
        return {left, row + top, right - left, 32u - __builtin_clz(bits) - top};
    }

    uint16_t pixel(const Colors &c, unsigned x, unsigned y, bool on) const
    {
        if (splash)
            return on ? (y < 46 ? c.accent : c.ink) : c.background;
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
