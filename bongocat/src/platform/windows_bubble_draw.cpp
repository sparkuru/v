#include "windows_bubble_draw.h"

#ifdef _WIN32
#include <d2d1.h>
#include <dwrite.h>
#include <wincodec.h>
#include <algorithm>
#include <cmath>

namespace {
template<class T> struct Ref {
    T *ptr = nullptr;
    Ref() = default;
    Ref(const Ref &) = delete;
    Ref &operator=(const Ref &) = delete;
    ~Ref() { if (ptr) ptr->Release(); }
    T *operator->() const { return ptr; }
};

struct Apartment {
    HRESULT result = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    ~Apartment() { if (SUCCEEDED(result)) CoUninitialize(); }
};

constexpr float inset = 2.0f;
constexpr float tip = 10.0f;
constexpr float x_pad = 17.0f;
constexpr float y_pad = 11.0f;
constexpr float line = 26.0f;
constexpr float radius = 14.0f;

using Point = D2D1_POINT_2F;
using Rect = D2D1_RECT_F;

/* Walk clockwise around a single contour so the tail has no seam. */
void edge(ID2D1GeometrySink *sink, Point a, Point b, bool tail) {
    if (tail) {
        const float x = (a.x + b.x) * 0.5f, y = (a.y + b.y) * 0.5f;
        const float dx = b.x == a.x ? 0.f : b.x > a.x ? 1.f : -1.f;
        const float dy = b.y == a.y ? 0.f : b.y > a.y ? 1.f : -1.f;
        sink->AddLine(Point{x - dx * 8, y - dy * 8});
        sink->AddLine(Point{x + dy * tip, y - dx * tip});
        sink->AddLine(Point{x + dx * 8, y + dy * 8});
    }
    sink->AddLine(b);
}

bool outline(ID2D1PathGeometry *path, Rect r, int tail) {
    Ref<ID2D1GeometrySink> sink;
    if (FAILED(path->Open(&sink.ptr))) return false;
    const float l = r.left, t = r.top, b = r.bottom, h = r.right;
    const Point start[] = {{l + radius, t}, {h, t + radius},
        {h - radius, b}, {l, b - radius}};
    const Point end[] = {{h - radius, t}, {h, b - radius},
        {l + radius, b}, {l, t + radius}};
    const Point corner[] = {{h, t}, {h, b}, {l, b}, {l, t}};
    const int direction[] = {3, 2, 0, 1};
    sink->BeginFigure(start[0], D2D1_FIGURE_BEGIN_FILLED);
    for (int i = 0; i < 4; ++i) {
        edge(sink.ptr, start[i], end[i], tail == direction[i]);
        D2D1_QUADRATIC_BEZIER_SEGMENT arc{corner[i], start[(i + 1) % 4]};
        sink->AddQuadraticBezier(&arc);
    }
    sink->EndFigure(D2D1_FIGURE_END_CLOSED);
    return SUCCEEDED(sink->Close());
}

bool paint(IWICBitmap *bitmap, IDWriteTextLayout *layout, Rect body, int tail,
        float dpi, Point origin) {
    Ref<ID2D1Factory> factory;
    Ref<ID2D1PathGeometry> path;
    Ref<ID2D1RenderTarget> target;
    Ref<ID2D1SolidColorBrush> brush;
    const auto props = D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_SOFTWARE,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
        dpi, dpi);
    if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &factory.ptr)) ||
        FAILED(factory->CreatePathGeometry(&path.ptr)) || !outline(path.ptr, body, tail) ||
        FAILED(factory->CreateWicBitmapRenderTarget(bitmap, props, &target.ptr)) ||
        FAILED(target->CreateSolidColorBrush(D2D1::ColorF(0xfffaf4), &brush.ptr)))
        return false;
    target->BeginDraw();
    target->Clear(D2D1::ColorF(0.f, 0.f, 0.f, 0.f));
    target->FillGeometry(path.ptr, brush.ptr);
    brush->SetColor(D2D1::ColorF(0xb68f9f));
    target->DrawGeometry(path.ptr, brush.ptr, 1.25f);
    brush->SetColor(D2D1::ColorF(0x302637));
    target->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
    target->DrawTextLayout(origin, layout, brush.ptr, D2D1_DRAW_TEXT_OPTIONS_CLIP);
    return SUCCEEDED(target->EndDraw());
}

HBITMAP copy_dib(IWICBitmap *bitmap, int width, int height) {
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = width;
    info.bmiHeader.biHeight = -height;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    void *pixels = nullptr;
    HBITMAP dib = CreateDIBSection(nullptr, &info, DIB_RGB_COLORS, &pixels, nullptr, 0);
    if (!dib) return nullptr;
    const UINT stride = static_cast<UINT>(width) * 4;
    if (FAILED(bitmap->CopyPixels(nullptr, stride, stride * static_cast<UINT>(height),
            static_cast<BYTE *>(pixels)))) {
        DeleteObject(dib);
        return nullptr;
    }
    return dib;
}
} // namespace

extern "C" HBITMAP bongo_bubble_bitmap(const char *utf8, UINT dpi, int max_width,
        int max_height, int tail, SIZE *size) {
    if (!size) return nullptr;
    *size = SIZE{};
    if (!utf8 || !*utf8 || tail < 0 || tail > 3 || dpi < 48 || dpi > 960) return nullptr;
    const float scale = static_cast<float>(dpi) / 96.f;
    const bool side = tail == 1 || tail == 2;
    const float extra_x = 2 * inset + (side ? tip : 0.f);
    const float extra_y = 2 * inset + (side ? 0.f : tip);
    const float limit = std::min(320.f, std::floor(max_width / scale) - extra_x);
    const float room = std::floor(max_height / scale) - extra_y - 2 * y_pad;
    if (limit < 64.f || room < line) return nullptr;

    WCHAR text[241];
    int length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8, -1, text, 241);
    if (length <= 1) return nullptr;
    Apartment apartment;
    if (FAILED(apartment.result) && apartment.result != RPC_E_CHANGED_MODE) return nullptr;
    Ref<IDWriteFactory> writer;
    Ref<IDWriteTextFormat> format;
    Ref<IDWriteTextLayout> layout;
    Ref<IDWriteInlineObject> ellipsis;
    const float rows = std::min(10.f, std::floor(room / line));
    const DWRITE_TRIMMING trim{DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0};
    if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
            reinterpret_cast<IUnknown **>(&writer.ptr))) ||
        FAILED(writer->CreateTextFormat(L"Microsoft YaHei UI", nullptr, DWRITE_FONT_WEIGHT_NORMAL,
            DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 17.f, L"zh-CN", &format.ptr)) ||
        FAILED(format->SetLineSpacing(DWRITE_LINE_SPACING_METHOD_UNIFORM, line, 19.f)) ||
        FAILED(writer->CreateEllipsisTrimmingSign(format.ptr, &ellipsis.ptr)) ||
        FAILED(format->SetTrimming(&trim, ellipsis.ptr)) ||
        FAILED(writer->CreateTextLayout(text, static_cast<UINT32>(length - 1), format.ptr,
            limit - 2 * x_pad, rows * line, &layout.ptr))) return nullptr;

    DWRITE_TEXT_METRICS metrics{};
    if (FAILED(layout->GetMetrics(&metrics))) return nullptr;
    // Keep the measured wrap width on multi-line layouts. Single lines can
    // shrink around their ink without changing any DirectWrite line breaks.
    const float width = metrics.lineCount > 1 ? limit :
        std::min(limit, std::max(64.f, std::ceil(metrics.width) + 2 * x_pad));
    const float height = std::min(rows * line, std::max(line, metrics.height)) + 2 * y_pad;
    const float left = inset + (tail == 1 ? tip : 0.f);
    const float top = inset + (tail == 3 ? tip : 0.f);
    const Rect body{left, top, left + width, top + height};
    const Point origin{left + (metrics.lineCount > 1 ? x_pad :
        std::max(x_pad, (width - metrics.width) * 0.5f)), top + y_pad};
    const int w = std::min(max_width, static_cast<int>(std::ceil((width + extra_x) * scale)));
    const int h = std::min(max_height, static_cast<int>(std::ceil((height + extra_y) * scale)));

    Ref<IWICImagingFactory> factory;
    Ref<IWICBitmap> bitmap;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
            IID_PPV_ARGS(&factory.ptr))) ||
        FAILED(factory->CreateBitmap(static_cast<UINT>(w), static_cast<UINT>(h),
            GUID_WICPixelFormat32bppPBGRA, WICBitmapCacheOnLoad, &bitmap.ptr)) ||
        !paint(bitmap.ptr, layout.ptr, body, tail, static_cast<float>(dpi), origin))
        return nullptr;
    HBITMAP result = copy_dib(bitmap.ptr, w, h);
    if (result) *size = SIZE{w, h};
    return result;
}
#endif
