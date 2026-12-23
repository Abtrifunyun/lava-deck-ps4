#ifndef SPIN_THEME_H
#define SPIN_THEME_H

#include <string>
#include "cross2d/c2d.h"

struct Theme {
    std::string id, name, about;
    bool supporter = false;
    c2d::Color background{18, 18, 22};
    c2d::Color panel{30, 30, 36};
    c2d::Color tile{46, 46, 54};
    c2d::Color text{236, 236, 236};
    c2d::Color soft{196, 196, 202};
    c2d::Color dim{140, 140, 150};
    c2d::Color accent{170, 110, 255};
    std::string motion;
    c2d::Color first, second;
    float strength = 0;
    std::string picture;

    bool isPlain() const { return (motion.empty() || strength <= 0) && picture.empty(); }

    c2d::Color ink(uint8_t alpha) const { return {text.r, text.g, text.b, alpha}; }

    c2d::Color glass() const { return {panel.r, panel.g, panel.b, (uint8_t) (isPlain() ? 255 : 205)}; }

    bool read(const std::string &folder);
};

extern Theme theme;

#define THEME_BG            theme.background
#define THEME_PANEL         theme.panel
#define THEME_TILE          theme.tile
#define THEME_TEXT          theme.text
#define THEME_SOFT          theme.soft
#define THEME_DIM           theme.dim
#define THEME_ACCENT        theme.accent
#define THEME_RAIL_W        72
#define THEME_CONTENT_X     104
#define THEME_HEADER_H      124
#define THEME_BAR_H         34
#define THEME_MARGIN        28
#define THEME_SIDE_W        380
#define THEME_SIDE_GAP      28
#define THEME_COVER         96
#define THEME_BIG_COVER     214
#define THEME_THUMB         44

enum FontSize {
    Small = 14,
    Medium = 18,
    Big = 22
};

#endif
