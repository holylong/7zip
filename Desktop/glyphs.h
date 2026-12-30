#pragma once

#include <QIcon>
#include <QPixmap>

// Shared 24 px line icons. Render the paths at high resolution for HiDPI.
namespace Glyph {
constexpr auto box = "M3 7l9-5 9 5v10l-9 5-9-5z M3 7l9 5 9-5 M12 12v10 M7.5 4.5l9 5";
constexpr auto unpack = "M3 13v6q0 2 2 2h14q2 0 2-2v-6 M12 15V3 M7 8l5-5 5 5";
constexpr auto shield = "M12 2l9 4v5c0 6-5 10-9 11-4-1-9-5-9-11V6z M8 12l3 3 5-6";
constexpr auto history = "M3 5v5h5 M3.6 10a9 9 0 1 1 .6 6 M12 7v5l3.5 2";
constexpr auto info = "M22 12a10 10 0 1 1-20 0 10 10 0 1 1 20 0 M12 11v5 M12 7.5v.2";
constexpr auto sliders = "M3 7h4m5 0h9M3 17h9m5 0h4 M12 7a2.5 2.5 0 1 1-5 0 2.5 2.5 0 1 1 5 0 M17 17a2.5 2.5 0 1 1-5 0 2.5 2.5 0 1 1 5 0";
constexpr auto files = "M9 2h7l5 5v9q0 2-2 2H9q-2 0-2-2V4q0-2 2-2z M15 2v6h6 M3 6v13q0 3 3 3h10 M11 13h6";
constexpr auto folder = "M2 7q0-3 3-3h4l3 3h7q3 0 3 3v7q0 3-3 3H5q-3 0-3-3z";
constexpr auto plus = "M12 4v16M4 12h16";
constexpr auto trash = "M3 6h18M9 6V3h6v3M5 6l1 14q0 1 2 1h8q2 0 2-1l1-14M10 10v7m4-7v7";
constexpr auto cross = "M6 6l12 12M18 6 6 18";
constexpr auto eye = "M2 12Q12-4 22 12 12 28 2 12 M15 12a3 3 0 1 1-6 0 3 3 0 1 1 6 0";
constexpr auto hidden = "M3 3l18 18 M9 5Q17 3 22 12l-3 4 M5 8l-3 4Q8 22 16 18 M9 10a3.6 3.6 0 0 0 5 5";
constexpr auto lock = "M6 10h12q2 0 2 2v7q0 2-2 2H6q-2 0-2-2v-7q0-2 2-2 M7 10V7a5 5 0 0 1 10 0v3 M12 14v3";
constexpr auto check = "M4 12l5 5L20 6";
constexpr auto arrow = "M4 12h16m-7-7 7 7-7 7";

inline QIcon icon(const char *path, const char *color = "#62708a")
{
    const QByteArray svg = QByteArrayLiteral("<svg xmlns='http://www.w3.org/2000/svg' width='72' height='72' viewBox='0 0 24 24'><path fill='none' stroke-linejoin='round' stroke-linecap='round' stroke-width='1.8' stroke='")
        + color + "' d='" + path + "'/></svg>";
    QPixmap pixels;
    pixels.loadFromData(svg, "SVG");
    return QIcon(pixels);
}
} // namespace Glyph
