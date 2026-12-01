#include "platform/windows/WindowsCompassHud.h"
#include "platform/windows/WindowsCompassResource.h"
#include "gameplay/items/KitCompass.h"
#include <wincodec.h>
#include <wrl/client.h>
#include <cstdio>

namespace horde::platform::windows {
using Microsoft::WRL::ComPtr;

namespace {
HRESULT DecodeAtlas(BYTE* pixels, UINT edge) {
    const HMODULE module = GetModuleHandleW(nullptr);
    const HRSRC resource = FindResourceW(module, MAKEINTRESOURCEW(IDR_KIT_COMPASS), MAKEINTRESOURCEW(10));
    if (!resource) return HRESULT_FROM_WIN32(ERROR_RESOURCE_NAME_NOT_FOUND);
    const DWORD bytes = SizeofResource(module, resource);
    auto* data = static_cast<BYTE*>(LockResource(LoadResource(module, resource)));
    if (!data || !bytes) return WINCODEC_ERR_BADIMAGE;

    ComPtr<IWICImagingFactory> factory;
    ComPtr<IWICStream> stream;
    ComPtr<IWICBitmapDecoder> decoder;
    ComPtr<IWICBitmapFrameDecode> frame;
    ComPtr<IWICFormatConverter> converter;
    ComPtr<IWICBitmapScaler> scaler;
    UINT width{}, height{};
    HRESULT hr = CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                  IID_PPV_ARGS(&factory));
    if (FAILED(hr)) return hr;
    if (FAILED(hr = factory->CreateStream(&stream))) return hr;
    if (FAILED(hr = stream->InitializeFromMemory(data, bytes))) return hr;
    if (FAILED(hr = factory->CreateDecoderFromStream(stream.Get(), nullptr, WICDecodeMetadataCacheOnDemand, &decoder))) return hr;
    if (FAILED(hr = decoder->GetFrame(0, &frame))) return hr;
    if (FAILED(hr = frame->GetSize(&width, &height))) return hr;
    if (width != 1024 || height != 1024) return WINCODEC_ERR_BADIMAGE;
    if (FAILED(hr = factory->CreateFormatConverter(&converter))) return hr;
    if (FAILED(hr = converter->Initialize(frame.Get(), GUID_WICPixelFormat32bppPBGRA,
            WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom))) return hr;
    if (FAILED(hr = factory->CreateBitmapScaler(&scaler))) return hr;
    if (FAILED(hr = scaler->Initialize(converter.Get(), edge, edge, WICBitmapInterpolationModeFant))) return hr;
    return scaler->CopyPixels(nullptr, edge * 4, edge * edge * 4, pixels);
}
}

WindowsCompassHud::WindowsCompassHud() : WindowsCompassHud(DecodeAtlas) {}

WindowsCompassHud::~WindowsCompassHud() { Reset(); }

void WindowsCompassHud::Reset() {
    if (dc_ && previous_) SelectObject(dc_, previous_);
    if (bitmap_) DeleteObject(bitmap_);
    if (dc_) DeleteDC(dc_);
    previous_ = nullptr;
    bitmap_ = nullptr;
    dc_ = nullptr;
    lastFrame_ = -1;
    tileSize_ = 0;
}

HRESULT WindowsCompassHud::LoadAtlas(int tileSize) {
    Reset();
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
    if (!dc_) return E_OUTOFMEMORY;
    bitmap_ = CreateDIBSection(dc_, &info, DIB_RGB_COLORS, &pixels, nullptr, 0);
    if (!bitmap_) { Reset(); return E_OUTOFMEMORY; }
    const HRESULT apartment = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    const HRESULT decoded = (SUCCEEDED(apartment) || apartment == RPC_E_CHANGED_MODE)
        ? decoder_(static_cast<BYTE*>(pixels), static_cast<UINT>(edge)) : apartment;
    if (SUCCEEDED(apartment)) CoUninitialize();
    if (FAILED(decoded)) { Reset(); return decoded; }
    previous_ = SelectObject(dc_, bitmap_);
    if (!previous_ || previous_ == HGDI_ERROR) { previous_ = nullptr; Reset(); return E_FAIL; }
    tileSize_ = tileSize;
    return S_OK;
}

bool WindowsCompassHud::Present(HWND control, int x, int y, int size, int frame) {
    if (size <= 0 || size > 256 || frame < 0 || frame >= gameplay::kKitCompassFrameCount) return false;
    if (size != tileSize_) {
        const auto now = GetTickCount64();
        if (invalidAtlas_ || now < retryAfter_) return false;
        const HRESULT hr = LoadAtlas(size);
        if (FAILED(hr)) {
            invalidAtlas_ = hr == HRESULT_FROM_WIN32(ERROR_RESOURCE_NAME_NOT_FOUND) ||
                hr == WINCODEC_ERR_BADIMAGE || hr == WINCODEC_ERR_UNKNOWNIMAGEFORMAT ||
                hr == WINCODEC_ERR_BADHEADER || hr == WINCODEC_ERR_BADSTREAMDATA;
            if (invalidAtlas_)
                std::fprintf(stderr, "Kit compass image resource is invalid (HRESULT 0x%08lX).\n",
                             static_cast<unsigned long>(hr));
            else
                retryAfter_ = now + 500;
            return false;
        }
        retryAfter_ = 0;
    }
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
