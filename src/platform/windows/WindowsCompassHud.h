#pragma once
#include <windows.h>

namespace horde::platform::windows {
// The case and card share one premultiplied bitmap. Turning only changes
// the source rectangle; decoding and scaling happen when the HUD size changes.
class WindowsCompassHud {
public:
    WindowsCompassHud() = default;
    ~WindowsCompassHud();
    WindowsCompassHud(const WindowsCompassHud&) = delete;
    WindowsCompassHud& operator=(const WindowsCompassHud&) = delete;
    bool Present(HWND control, int x, int y, int size, int frame);

private:
    void Reset();
    bool LoadAtlas(int tileSize);
    HDC dc_{};
    HBITMAP bitmap_{};
    HGDIOBJ previous_{};
    int tileSize_{}, lastFrame_{-1}, lastX_{}, lastY_{};
};
}
