#include "ClipboardImage.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#endif

#include <cstring>
#include <vector>

namespace clipboardimage {

#ifdef _WIN32
namespace {
struct ClipboardGuard {
    bool ok = false;
    ClipboardGuard() { ok = OpenClipboard(nullptr) != 0; }
    ~ClipboardGuard() {
        if (ok)
            CloseClipboard();
    }
};

// Bitmap do Windows (DIB) de 24 ou 32 bits, sem compressão: vira imagem opaca.
juce::Image fromDib(const unsigned char* d, std::size_t size) {
    if (size < sizeof(BITMAPINFOHEADER))
        return {};
    BITMAPINFOHEADER h;
    std::memcpy(&h, d, sizeof h);
    const int bpp = h.biBitCount;
    if (h.biSize < sizeof(BITMAPINFOHEADER) || (bpp != 24 && bpp != 32) || (h.biCompression != BI_RGB && h.biCompression != BI_BITFIELDS) || h.biWidth <= 0 ||
        h.biHeight == 0 || h.biWidth > 8192 || std::abs(h.biHeight) > 8192)
        return {};
    const int w = h.biWidth, ht = std::abs(h.biHeight);
    const bool topDown = h.biHeight < 0;
    std::size_t off = h.biSize;
    if (h.biCompression == BI_BITFIELDS && h.biSize == sizeof(BITMAPINFOHEADER))
        off += 12;
    off += static_cast<std::size_t>(h.biClrUsed) * 4;
    const std::size_t stride = ((static_cast<std::size_t>(w) * static_cast<std::size_t>(bpp) + 31) / 32) * 4;
    if (off + stride * static_cast<std::size_t>(ht) > size)
        return {};
    juce::Image img(juce::Image::RGB, w, ht, false);
    juce::Image::BitmapData bd(img, juce::Image::BitmapData::writeOnly);
    for (int y = 0; y < ht; ++y) {
        const unsigned char* row = d + off + stride * static_cast<std::size_t>(topDown ? y : ht - 1 - y);
        for (int x = 0; x < w; ++x) {
            const unsigned char* px = row + x * (bpp / 8);
            bd.setPixelColour(x, y, juce::Colour(px[2], px[1], px[0]));
        }
    }
    return img;
}
} // namespace

juce::Image read() {
    ClipboardGuard cb;
    if (!cb.ok)
        return {};
    static const UINT pngFormat = RegisterClipboardFormatW(L"PNG");
    if (HANDLE h = GetClipboardData(pngFormat)) {
        if (const void* p = GlobalLock(h)) {
            auto img = juce::ImageFileFormat::loadFrom(p, GlobalSize(h));
            GlobalUnlock(h);
            if (img.isValid())
                return img;
        }
    }
    if (HANDLE h = GetClipboardData(CF_HDROP)) {
        wchar_t path[MAX_PATH] = {};
        if (DragQueryFileW(static_cast<HDROP>(h), 0, path, MAX_PATH) > 0) {
            const juce::File f{juce::String(path)};
            if (f.hasFileExtension("png;jpg;jpeg")) {
                auto img = juce::ImageFileFormat::loadFrom(f);
                if (img.isValid())
                    return img;
            }
        }
    }
    if (HANDLE h = GetClipboardData(CF_DIB)) {
        if (const void* p = GlobalLock(h)) {
            auto img = fromDib(static_cast<const unsigned char*>(p), GlobalSize(h));
            GlobalUnlock(h);
            if (img.isValid())
                return img;
        }
    }
    return {};
}

juce::Image decodeDib(const unsigned char* data, std::size_t size) { return fromDib(data, size); }

bool available() {
    static const UINT pngFormat = RegisterClipboardFormatW(L"PNG");
    return IsClipboardFormatAvailable(pngFormat) || IsClipboardFormatAvailable(CF_DIB) || IsClipboardFormatAvailable(CF_HDROP);
}
#else
juce::Image decodeDib(const unsigned char*, std::size_t) { return {}; }
juce::Image read() { return {}; }
bool available() { return false; }
#endif

bool saveSquarePng(const juce::Image& img, const juce::File& file, int side) {
    if (!img.isValid())
        return false;
    const int s = std::min(img.getWidth(), img.getHeight());
    auto square = img.getClippedImage({(img.getWidth() - s) / 2, (img.getHeight() - s) / 2, s, s});
    const int out = std::min(side, s);
    auto scaledImg = square.rescaled(out, out, juce::Graphics::highResamplingQuality);
    file.deleteFile();
    juce::FileOutputStream os(file);
    if (!os.openedOk())
        return false;
    juce::PNGImageFormat png;
    return png.writeImageToStream(scaledImg, os);
}

} // namespace clipboardimage
