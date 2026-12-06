#include "renderer.h"

#include <algorithm>
#include <cmath>

namespace vb {

namespace {
inline D2D1_COLOR_F toD2D(Color c) {
    return D2D1::ColorF(c.r, c.g, c.b, c.a);
}
} // namespace

Renderer::~Renderer() {
    discardDeviceResources();
}

bool Renderer::init(HWND hwnd) {
    hwnd_ = hwnd;

    HRESULT hr = D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, d2dFactory_.GetAddressOf());
    if (FAILED(hr)) return false;

    hr = DWriteCreateFactory(
        DWRITE_FACTORY_TYPE_SHARED,
        __uuidof(IDWriteFactory),
        reinterpret_cast<IUnknown**>(dwriteFactory_.GetAddressOf()));
    if (FAILED(hr)) return false;

    auto makeFormat = [&](const wchar_t* family, DWRITE_FONT_WEIGHT weight, float size,
                          Microsoft::WRL::ComPtr<IDWriteTextFormat>& out) -> bool {
        HRESULT fhr = dwriteFactory_->CreateTextFormat(
            family, nullptr, weight, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
            size, L"en-us", out.GetAddressOf());
        if (SUCCEEDED(fhr)) {
            out->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        }
        return SUCCEEDED(fhr);
    };

    if (!makeFormat(L"Segoe UI", DWRITE_FONT_WEIGHT_BLACK, 64.0f, fmtTitle_)) return false;
    if (!makeFormat(L"Segoe UI", DWRITE_FONT_WEIGHT_BOLD, 30.0f, fmtHeading_)) return false;
    if (!makeFormat(L"Segoe UI", DWRITE_FONT_WEIGHT_SEMI_BOLD, 18.0f, fmtBody_)) return false;
    if (!makeFormat(L"Segoe UI", DWRITE_FONT_WEIGHT_NORMAL, 14.0f, fmtSmall_)) return false;
    if (!makeFormat(L"Consolas", DWRITE_FONT_WEIGHT_BOLD, 28.0f, fmtHudLarge_)) return false;
    if (!makeFormat(L"Consolas", DWRITE_FONT_WEIGHT_BOLD, 16.0f, fmtHudSmall_)) return false;

    RECT rc{};
    GetClientRect(hwnd_, &rc);
    updateViewportMetrics(static_cast<uint32_t>(rc.right - rc.left),
                          static_cast<uint32_t>(rc.bottom - rc.top));

    return createDeviceResources();
}

bool Renderer::createDeviceResources() {
    if (target_) return true;

    RECT rc{};
    GetClientRect(hwnd_, &rc);
    D2D1_SIZE_U size = D2D1::SizeU(
        static_cast<UINT32>(std::max<LONG>(1, rc.right - rc.left)),
        static_cast<UINT32>(std::max<LONG>(1, rc.bottom - rc.top)));

    D2D1_RENDER_TARGET_PROPERTIES props = D2D1::RenderTargetProperties();
    props.dpiX = 96.0f;
    props.dpiY = 96.0f;

    HRESULT hr = d2dFactory_->CreateHwndRenderTarget(
        props,
        D2D1::HwndRenderTargetProperties(hwnd_, size, D2D1_PRESENT_OPTIONS_NONE),
        target_.GetAddressOf());
    if (FAILED(hr)) return false;

    target_->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    target_->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_CLEARTYPE);

    hr = target_->CreateSolidColorBrush(D2D1::ColorF(D2D1::ColorF::White), brush_.GetAddressOf());
    return SUCCEEDED(hr);
}

void Renderer::discardDeviceResources() {
    brush_.Reset();
    target_.Reset();
}

void Renderer::updateViewportMetrics(uint32_t pixelWidth, uint32_t pixelHeight) {
    float w = static_cast<float>(std::max(1u, pixelWidth));
    float h = static_cast<float>(std::max(1u, pixelHeight));
    scale_ = std::min(w / kLogicalWidth, h / kLogicalHeight);
    offsetX_ = (w - kLogicalWidth * scale_) * 0.5f;
    offsetY_ = (h - kLogicalHeight * scale_) * 0.5f;
}

void Renderer::resize(uint32_t width, uint32_t height) {
    updateViewportMetrics(width, height);
    if (target_) {
        target_->Resize(D2D1::SizeU(std::max(1u, width), std::max(1u, height)));
    }
}

Vec2 Renderer::clientToLogical(float clientX, float clientY) const {
    float lx = (clientX - offsetX_) / scale_;
    float ly = (clientY - offsetY_) / scale_;
    return {clampf(lx, 0.0f, kLogicalWidth), clampf(ly, 0.0f, kLogicalHeight)};
}

bool Renderer::beginFrame(Color clearColor, Vec2 shakeOffset) {
    if (!createDeviceResources()) {
        return false;
    }

    currentShake_ = shakeOffset;
    target_->BeginDraw();
    target_->SetTransform(D2D1::Matrix3x2F::Identity());
    target_->Clear(D2D1::ColorF(0.015f, 0.02f, 0.045f, 1.0f));

    // Clip and fill logical arena background
    setWorldShake(shakeOffset);
    fillRect(-40.0f, -40.0f, kLogicalWidth + 80.0f, kLogicalHeight + 80.0f, clearColor);
    return true;
}

void Renderer::endFrame() {
    if (!target_) return;
    HRESULT hr = target_->EndDraw();
    if (hr == D2DERR_RECREATE_TARGET) {
        discardDeviceResources();
    }
}

void Renderer::setWorldShake(Vec2 shakeOffset) {
    if (!target_) return;
    D2D1::Matrix3x2F mat =
        D2D1::Matrix3x2F::Translation(shakeOffset.x, shakeOffset.y) *
        D2D1::Matrix3x2F::Scale(scale_, scale_) *
        D2D1::Matrix3x2F::Translation(offsetX_, offsetY_);
    target_->SetTransform(mat);
}

void Renderer::resetTransform() {
    if (!target_) return;
    D2D1::Matrix3x2F mat =
        D2D1::Matrix3x2F::Scale(scale_, scale_) *
        D2D1::Matrix3x2F::Translation(offsetX_, offsetY_);
    target_->SetTransform(mat);
}

ID2D1SolidColorBrush* Renderer::getBrush(Color color) {
    brush_->SetColor(toD2D(color));
    return brush_.Get();
}

IDWriteTextFormat* Renderer::getFormat(FontStyle style) {
    switch (style) {
    case FontStyle::Title: return fmtTitle_.Get();
    case FontStyle::Heading: return fmtHeading_.Get();
    case FontStyle::Body: return fmtBody_.Get();
    case FontStyle::Small: return fmtSmall_.Get();
    case FontStyle::HudLarge: return fmtHudLarge_.Get();
    case FontStyle::HudSmall: return fmtHudSmall_.Get();
    }
    return fmtBody_.Get();
}

void Renderer::drawLine(Vec2 a, Vec2 b, Color color, float thickness) {
    if (!target_) return;
    target_->DrawLine(D2D1::Point2F(a.x, a.y), D2D1::Point2F(b.x, b.y),
                      getBrush(color), thickness);
}

void Renderer::drawCircle(Vec2 center, float radius, Color color, float thickness) {
    if (!target_) return;
    D2D1_ELLIPSE ellipse = D2D1::Ellipse(D2D1::Point2F(center.x, center.y), radius, radius);
    target_->DrawEllipse(ellipse, getBrush(color), thickness);
}

void Renderer::fillCircle(Vec2 center, float radius, Color color) {
    if (!target_) return;
    D2D1_ELLIPSE ellipse = D2D1::Ellipse(D2D1::Point2F(center.x, center.y), radius, radius);
    target_->FillEllipse(ellipse, getBrush(color));
}

void Renderer::drawGlowCircle(Vec2 center, float radius, Color color, float thickness) {
    if (!target_) return;
    drawCircle(center, radius, color.withAlpha(color.a * 0.22f), thickness * 3.4f);
    drawCircle(center, radius, color.withAlpha(color.a * 0.45f), thickness * 1.9f);
    drawCircle(center, radius, color, thickness);
}

void Renderer::drawRect(float x, float y, float w, float h, Color color, float thickness) {
    if (!target_) return;
    target_->DrawRectangle(D2D1::RectF(x, y, x + w, y + h), getBrush(color), thickness);
}

void Renderer::fillRect(float x, float y, float w, float h, Color color) {
    if (!target_) return;
    target_->FillRectangle(D2D1::RectF(x, y, x + w, y + h), getBrush(color));
}

void Renderer::drawRoundedRect(float x, float y, float w, float h, float radius, Color color, float thickness) {
    if (!target_) return;
    target_->DrawRoundedRectangle(
        D2D1::RoundedRect(D2D1::RectF(x, y, x + w, y + h), radius, radius),
        getBrush(color), thickness);
}

void Renderer::fillRoundedRect(float x, float y, float w, float h, float radius, Color color) {
    if (!target_) return;
    target_->FillRoundedRectangle(
        D2D1::RoundedRect(D2D1::RectF(x, y, x + w, y + h), radius, radius),
        getBrush(color));
}

void Renderer::drawPolygon(const std::vector<Vec2>& pts, Color stroke, float thickness,
                           Color fill, bool glow) {
    if (!target_ || pts.size() < 3) return;

    Microsoft::WRL::ComPtr<ID2D1PathGeometry> geo;
    if (FAILED(d2dFactory_->CreatePathGeometry(geo.GetAddressOf()))) return;

    Microsoft::WRL::ComPtr<ID2D1GeometrySink> sink;
    if (FAILED(geo->Open(sink.GetAddressOf()))) return;

    sink->BeginFigure(D2D1::Point2F(pts[0].x, pts[0].y),
                      fill.a > 0.0f ? D2D1_FIGURE_BEGIN_FILLED : D2D1_FIGURE_BEGIN_HOLLOW);
    for (size_t i = 1; i < pts.size(); ++i) {
        sink->AddLine(D2D1::Point2F(pts[i].x, pts[i].y));
    }
    sink->EndFigure(D2D1_FIGURE_END_CLOSED);
    sink->Close();

    if (fill.a > 0.0f) {
        target_->FillGeometry(geo.Get(), getBrush(fill));
    }
    if (glow) {
        target_->DrawGeometry(geo.Get(), getBrush(stroke.withAlpha(stroke.a * 0.22f)), thickness * 3.5f);
        target_->DrawGeometry(geo.Get(), getBrush(stroke.withAlpha(stroke.a * 0.48f)), thickness * 1.9f);
    }
    target_->DrawGeometry(geo.Get(), getBrush(stroke), thickness);
}

void Renderer::drawRegularPolygon(Vec2 center, float radius, int sides, float angleRad,
                                  Color stroke, float thickness, Color fill, bool glow) {
    if (sides < 3) return;
    std::vector<Vec2> pts;
    pts.reserve(static_cast<size_t>(sides));
    for (int i = 0; i < sides; ++i) {
        float a = angleRad + (kTwoPi * static_cast<float>(i)) / static_cast<float>(sides);
        pts.push_back(center + Vec2::fromAngle(a) * radius);
    }
    drawPolygon(pts, stroke, thickness, fill, glow);
}

void Renderer::drawBezier(Vec2 p0, Vec2 c1, Vec2 c2, Vec2 p1, Color color,
                          float thickness, bool glow) {
    if (!target_) return;

    Microsoft::WRL::ComPtr<ID2D1PathGeometry> geo;
    if (FAILED(d2dFactory_->CreatePathGeometry(geo.GetAddressOf()))) return;

    Microsoft::WRL::ComPtr<ID2D1GeometrySink> sink;
    if (FAILED(geo->Open(sink.GetAddressOf()))) return;

    sink->BeginFigure(D2D1::Point2F(p0.x, p0.y), D2D1_FIGURE_BEGIN_HOLLOW);
    sink->AddBezier(D2D1::BezierSegment(
        D2D1::Point2F(c1.x, c1.y),
        D2D1::Point2F(c2.x, c2.y),
        D2D1::Point2F(p1.x, p1.y)));
    sink->EndFigure(D2D1_FIGURE_END_OPEN);
    sink->Close();

    if (glow) {
        target_->DrawGeometry(geo.Get(), getBrush(color.withAlpha(color.a * 0.22f)), thickness * 3.2f);
        target_->DrawGeometry(geo.Get(), getBrush(color.withAlpha(color.a * 0.45f)), thickness * 1.8f);
    }
    target_->DrawGeometry(geo.Get(), getBrush(color), thickness);
}

void Renderer::drawClosedBlob(const std::vector<Vec2>& pts, Color stroke, float thickness,
                              Color fill, bool glow) {
    if (!target_ || pts.size() < 3) return;

    Microsoft::WRL::ComPtr<ID2D1PathGeometry> geo;
    if (FAILED(d2dFactory_->CreatePathGeometry(geo.GetAddressOf()))) return;

    Microsoft::WRL::ComPtr<ID2D1GeometrySink> sink;
    if (FAILED(geo->Open(sink.GetAddressOf()))) return;

    const size_t n = pts.size();
    sink->BeginFigure(D2D1::Point2F(pts[0].x, pts[0].y),
                      fill.a > 0.0f ? D2D1_FIGURE_BEGIN_FILLED : D2D1_FIGURE_BEGIN_HOLLOW);

    // Catmull-Rom spline converted to cubic Bezier segments
    constexpr float kTension = 1.0f / 6.0f;
    for (size_t i = 0; i < n; ++i) {
        Vec2 p0 = pts[(i + n - 1) % n];
        Vec2 p1 = pts[i];
        Vec2 p2 = pts[(i + 1) % n];
        Vec2 p3 = pts[(i + 2) % n];

        Vec2 c1 = p1 + (p2 - p0) * kTension;
        Vec2 c2 = p2 - (p3 - p1) * kTension;

        sink->AddBezier(D2D1::BezierSegment(
            D2D1::Point2F(c1.x, c1.y),
            D2D1::Point2F(c2.x, c2.y),
            D2D1::Point2F(p2.x, p2.y)));
    }

    sink->EndFigure(D2D1_FIGURE_END_CLOSED);
    sink->Close();

    if (fill.a > 0.0f) {
        target_->FillGeometry(geo.Get(), getBrush(fill));
    }
    if (glow) {
        target_->DrawGeometry(geo.Get(), getBrush(stroke.withAlpha(stroke.a * 0.22f)), thickness * 3.4f);
        target_->DrawGeometry(geo.Get(), getBrush(stroke.withAlpha(stroke.a * 0.48f)), thickness * 1.85f);
    }
    target_->DrawGeometry(geo.Get(), getBrush(stroke), thickness);
}

void Renderer::drawAlienEye(Vec2 center, float radius, float lookAngle, float slitAspect,
                            Color rimColor, Color irisColor, Color pupilColor) {
    if (!target_ || radius <= 1.0f) return;

    Vec2 lookOffset = Vec2::fromAngle(lookAngle) * (radius * 0.22f);
    Vec2 irisPos = center + lookOffset;

    fillCircle(center, radius, Color{0.03f, 0.02f, 0.06f, 0.92f});
    drawGlowCircle(center, radius, rimColor, 1.4f);
    fillCircle(irisPos, radius * 0.62f, irisColor);

    // Oriented vertical slit pupil via smooth closed Bezier
    Vec2 fwd = Vec2::fromAngle(lookAngle);
    Vec2 side{-fwd.y, fwd.x};
    float halfH = radius * 0.50f;
    float halfW = radius * clampf(slitAspect, 0.08f, 0.45f);

    Vec2 top = irisPos + side * halfH;
    Vec2 bot = irisPos - side * halfH;
    Vec2 right = irisPos + fwd * halfW;
    Vec2 left = irisPos - fwd * halfW;

    Microsoft::WRL::ComPtr<ID2D1PathGeometry> geo;
    if (FAILED(d2dFactory_->CreatePathGeometry(geo.GetAddressOf()))) return;
    Microsoft::WRL::ComPtr<ID2D1GeometrySink> sink;
    if (FAILED(geo->Open(sink.GetAddressOf()))) return;

    sink->BeginFigure(D2D1::Point2F(top.x, top.y), D2D1_FIGURE_BEGIN_FILLED);
    sink->AddBezier(D2D1::BezierSegment(
        D2D1::Point2F(right.x, top.y * 0.4f + right.y * 0.6f),
        D2D1::Point2F(right.x, bot.y * 0.4f + right.y * 0.6f),
        D2D1::Point2F(bot.x, bot.y)));
    sink->AddBezier(D2D1::BezierSegment(
        D2D1::Point2F(left.x, bot.y * 0.4f + left.y * 0.6f),
        D2D1::Point2F(left.x, top.y * 0.4f + left.y * 0.6f),
        D2D1::Point2F(top.x, top.y)));
    sink->EndFigure(D2D1_FIGURE_END_CLOSED);
    sink->Close();

    target_->FillGeometry(geo.Get(), getBrush(pupilColor));
}

void Renderer::drawText(const std::wstring& text, float x, float y, float w, float h,
                        Color color, FontStyle style, TextAlign align) {
    if (!target_ || text.empty()) return;
    IDWriteTextFormat* fmt = getFormat(style);
    if (!fmt) return;

    switch (align) {
    case TextAlign::Left: fmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING); break;
    case TextAlign::Center: fmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER); break;
    case TextAlign::Right: fmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING); break;
    }

    target_->DrawText(
        text.c_str(),
        static_cast<UINT32>(text.size()),
        fmt,
        D2D1::RectF(x, y, x + w, y + h),
        getBrush(color));
}

} // namespace vb
