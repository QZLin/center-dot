#include "ui.h"

namespace {
Argb dotPixel(int x, int y, const Settings& settings) {
    // Supersample the two rings and average premultiplied BGRA for the layered window.
    constexpr int steps = 4;
    constexpr unsigned samples = steps * steps;
    const double radius = settings.size / 2.0;
    const double innerRadius = radius - 1.0;
    unsigned alpha = 0, red = 0, green = 0, blue = 0;
    for (int sy = 0; sy < steps; ++sy) {
        for (int sx = 0; sx < steps; ++sx) {
            const double dx = x + (sx + 0.5) / steps - radius;
            const double dy = y + (sy + 0.5) / steps - radius;
            const double distance = dx * dx + dy * dy;
            if (distance > radius * radius) {
                continue;
            }
            const Argb color = distance <= innerRadius * innerRadius ? settings.fillColor : settings.contourColor;
            const unsigned a = color >> 24;
            alpha += a;
            red += ((color >> 16) & 0xff) * a;
            green += ((color >> 8) & 0xff) * a;
            blue += (color & 0xff) * a;
        }
    }
    constexpr unsigned divisor = samples * 255;
    const auto channel = [=](unsigned sum) { return (sum + divisor / 2) / divisor; };
    return (((alpha + samples / 2) / samples) << 24) |
           (channel(red) << 16) | (channel(green) << 8) | channel(blue);
}
}

bool drawDot(HWND window, const Settings& settings) {
    const HDC surface = CreateCompatibleDC(nullptr);
    if (!surface) {
        return false;
    }
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = settings.size;
    info.bmiHeader.biHeight = -settings.size;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    const HBITMAP bitmap = CreateDIBSection(surface, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    bool drawn = false;
    if (bitmap) {
        const HGDIOBJ previous = SelectObject(surface, bitmap);
        if (previous) {
            auto* pixels = static_cast<Argb*>(bits);
            for (int y = 0; y < settings.size; ++y) {
                for (int x = 0; x < settings.size; ++x) {
                    pixels[y * settings.size + x] = dotPixel(x, y, settings);
                }
            }
            POINT position{settings.x, settings.y};
            SIZE size{settings.size, settings.size};
            POINT origin{};
            BLENDFUNCTION blend{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
            drawn = UpdateLayeredWindow(window, nullptr, &position, &size, surface, &origin, 0, &blend,
                                        ULW_ALPHA) != FALSE;
            SelectObject(surface, previous);
        }
        DeleteObject(bitmap);
    }
    DeleteDC(surface);
    return drawn;
}
