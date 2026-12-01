#include "platform/windows/WindowsCompassHud.h"
#include <wincodec.h>
#include <cstdio>
#include <cstring>

namespace {
int transientCalls{}, invalidCalls{};
HRESULT FailOnce(BYTE* pixels, UINT edge) {
    if (++transientCalls == 1) return E_OUTOFMEMORY;
    std::memset(pixels, 255, edge * edge * 4);
    return S_OK;
}
HRESULT InvalidImage(BYTE*, UINT) {
    ++invalidCalls;
    return WINCODEC_ERR_BADIMAGE;
}
}

int main() {
    using horde::platform::windows::WindowsCompassHud;
    HWND window = CreateWindowExW(WS_EX_LAYERED | WS_EX_NOACTIVATE, L"STATIC", L"",
                                   WS_POPUP, 0, 0, 64, 64, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!window) return 1;
    WindowsCompassHud retry(FailOnce), bad(InvalidImage);
    const bool firstFailed = !retry.Present(window, 0, 0, 64, 0);
    const bool throttled = !retry.Present(window, 0, 0, 64, 0) && transientCalls == 1;
    const bool corruptRejected = !bad.Present(window, 0, 0, 64, 0);
    Sleep(550);
    const bool recovered = retry.Present(window, 0, 0, 64, 0) &&
                           retry.Present(window, 0, 0, 64, 16) && transientCalls == 2;
    const bool corruptRetired = !bad.Present(window, 0, 0, 80, 16) && invalidCalls == 1;
    DestroyWindow(window);
    if (firstFailed && throttled && corruptRejected && recovered && corruptRetired) return 0;
    std::fprintf(stderr, "Compass retry: first=%d throttled=%d recovered=%d corrupt=%d retired=%d\n",
                 firstFailed, throttled, recovered, corruptRejected, corruptRetired);
    return 1;
}
