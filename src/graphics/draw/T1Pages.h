#pragma once
#include <cstdint>

namespace T1Dashboard
{
enum class Page : uint8_t {
    Home,
    Apps,
    Messages,
    Mesh,
    Navigation,
    Trip,
    Sensors,
    Utilities,
    Settings,
    Inbox,
    Read,
    Nodes,
    Node,
    Network,
    Compass,
    Position,
    Stats,
    Activity,
    Watch,
    Timer,
    Display,
    Power,
    System,
    Diagnostics
};
struct Cursor {
    Page page = Page::Home;
    unsigned index = 0;
};
struct History {
    Cursor entries[6]{};
    unsigned depth = 0;
    Cursor &current() { return entries[depth]; }
    void open(Page page, unsigned index = 0)
    {
        if (depth < 5)
            entries[++depth] = {page, index};
    }
    void back()
    {
        if (depth)
            --depth;
    }
    void move(unsigned count, bool forward)
    {
        auto &i = current().index;
        i = count ? (i + (forward ? 1 : count - 1)) % count : 0;
    }
};

struct Span {
    unsigned first;
    unsigned end;
};
inline Span changes(const uint8_t *next, const uint8_t *last, unsigned width)
{
    unsigned first = 0;
    while (first < width && next[first] == last[first])
        ++first;
    while (width > first && next[width - 1] == last[width - 1])
        --width;
    return {first, width};
}
} // namespace T1Dashboard
