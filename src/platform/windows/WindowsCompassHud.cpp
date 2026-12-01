#include "platform/windows/WindowsCompassHud.h"
#include "platform/windows/WindowsCompassResource.h"
#include "gameplay/items/KitCompass.h"
#include <wincodec.h>
#include <wrl/client.h>

namespace horde::platform::windows {
using Microsoft::WRL::ComPtr;

namespace {
bool DecodeAtlas(BYTE* pixels, UINT edge) {
    const HMODULE module = GetModuleHandleW(nullptr);
    const HRSRC resource = FindResourceW(module, MAKEINTRESOURCEW(IDR_KIT_COMPASS), MAKEINTRESOURCEW(10));
    if (!resource) return false;
    const DWORD bytes = SizeofResource(module, resource);
    auto* data = static_cast<BYTE*>(LockResource(LoadResource(module, resource)));
    if (!data || !bytes) return false;

    ComPtr<IWICImagingFactory> factory;
    ComPtr<IWICStream> stream;
    ComPtr<IWICBitmapDecoder> decoder;
    ComPtr<IWICBitmapFrameDecode> frame;
    ComPtr<IWICFormatConverter> converter;
    ComPtr<IWICBitmapScaler> scaler;
    UINT width{}, height{};
    return SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                      IID_PPV_ARGS(&factory))) &&
           SUCCEEDED(factory->CreateStream(&stream)) &&
           SUCCEEDED(stream->InitializeFromMemory(data, bytes)) &&
           SUCCEEDED(factory->CreateDecoderFromStream(stream.Get(), nullptr, WICDecodeMetadataCacheOnDemand, &decoder)) &&
           SUCCEEDED(decoder->GetFrame(0, &frame)) && SUCCEEDED(frame->GetSize(&width, &height)) &&
           width == 1024 && height == 1024 &&
           SUCCEEDED(factory->CreateFormatConverter(&converter)) &&
           SUCCEEDED(converter->Initialize(frame.Get(), GUID_WICPixelFormat32bppPBGRA,
                                           WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom)) &&
           SUCCEEDED(factory->CreateBitmapScaler(&scaler)) &&
           SUCCEEDED(scaler->Initialize(converter.Get(), edge, edge, WICBitmapInterpolationModeFant)) &&
           SUCCEEDED(scaler->CopyPixels(nullptr, edge * 4, edge * edge * 4, pixels));
}
}

WindowsCompassHud::~WindowsCompassHud() { Reset(); }

void WindowsCompassHud::Reset() {
    if (dc_ && previous_) SelectObject(dc_, previous_);
    if (bitmap_) DeleteObject(bitmap_);
    if (dc_) DeleteDC(dc_);
    previous_ = nullptr;
    bitmap_ = nullptr;
    dc_ = nullptr;
    lastFrame_ = -1;
}

bool WindowsCompassHud::LoadAtlas(int tileSize) {
    Reset();
    tileSize_ = tileSize;
    const int edge = tileSize * gameplay::kKitCompassFramesPerRow;
    BITMAPINFO info{};
    auto& header = info.bmiHeader;
    header.biSize = sizeof(header);
    header.biWidth = edge;
    header.biHeight = -edge;
    header.biPlanes = 1;
    header.biBitCount = 32;
    header.biCompression = BI_RGB;
    void* pixels = nullptr;
    dc_ = CreateCompatibleDC(nullptr);
    if (!dc_) return false;
    bitmap_ = CreateDIBSection(dc_, &info, DIB_RGB_COLORS, &pixels, nullptr, 0);
    if (!bitmap_) { Reset(); return false; }
    const HRESULT apartment = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    const bool decoded = (SUCCEEDED(apartment) || apartment == RPC_E_CHANGED_MODE) &&
                         DecodeAtlas(static_cast<BYTE*>(pixels), static_cast<UINT>(edge));
    if (SUCCEEDED(apartment)) CoUninitialize();
    if (!decoded) { Reset(); return false; }
    previous_ = SelectObject(dc_, bitmap_);
    if (!previous_ || previous_ == HGDI_ERROR) { previous_ = nullptr; Reset(); return false; }
    return true;
}

bool WindowsCompassHud::Present(HWND control, int x, int y, int size, int frame) {
    if (size <= 0 || size > 256 || frame < 0 || frame >= gameplay::kKitCompassFrameCount) return false;
    if (size != tileSize_ && !LoadAtlas(size)) return false;
    if (!dc_) return false;
    if (lastFrame_ == frame && lastX_ == x && lastY_ == y) return true;
    if (lastFrame_ < 0 || lastX_ != x || lastY_ != y)
        SetWindowPos(control, nullptr, x, y, size, size, SWP_NOACTIVATE | SWP_NOZORDER);
    SIZE extent{size, size};
    POINT source{size * (frame % gameplay::kKitCompassFramesPerRow),
                 size * (frame / gameplay::kKitCompassFramesPerRow)};
    BLENDFUNCTION alpha{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
    if (!UpdateLayeredWindow(control, nullptr, nullptr, &extent, dc_, &source, 0, &alpha, ULW_ALPHA))
        return false;
    lastFrame_ = frame;
    lastX_ = x;
    lastY_ = y;
    return true;
}
}
