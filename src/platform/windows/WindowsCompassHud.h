#pragma once
#include <windows.h>

namespace horde::platform::windows {
// The case and card share one premultiplied bitmap. Turning only changes
// the source rectangle; decoding and scaling happen when the HUD size changes.
class WindowsCompassHud {
public:
    using AtlasDecoder = HRESULT (*)(BYTE* pixels, UINT edge);
    WindowsCompassHud();
    explicit WindowsCompassHud(AtlasDecoder decoder) : decoder_(decoder) {}
    ~WindowsCompassHud();
    WindowsCompassHud(const WindowsCompassHud&) = delete;
    WindowsCompassHud& operator=(const WindowsCompassHud&) = delete;
    bool Present(HWND control, int x, int y, int size, int frame);

private:
    void Reset();
    HRESULT LoadAtlas(int tileSize);
    AtlasDecoder decoder_;
    ULONGLONG retryAfter_{};
    bool invalidAtlas_{};
    HDC dc_{};
    HBITMAP bitmap_{};
    HGDIOBJ previous_{};
    int tileSize_{}, lastFrame_{-1}, lastX_{}, lastY_{};
};
}
