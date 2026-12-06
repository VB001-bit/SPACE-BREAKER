#pragma once

#include "math_utils.h"

#include <d2d1.h>
#include <dwrite.h>
#include <wrl/client.h>

#include <string>
#include <vector>

namespace vb {

enum class FontStyle {
    Title,
    Heading,
    Body,
    Small,
    HudLarge,
    HudSmall,
};

enum class TextAlign {
    Left,
    Center,
    Right,
};

class Renderer {
public:
    static constexpr float kLogicalWidth = 1280.0f;
    static constexpr float kLogicalHeight = 720.0f;

    Renderer() = default;
    ~Renderer();

    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    bool init(HWND hwnd);
    void resize(uint32_t width, uint32_t height);

    bool beginFrame(Color clearColor, Vec2 shakeOffset);
    void endFrame();

    Vec2 clientToLogical(float clientX, float clientY) const;

    void setWorldShake(Vec2 shakeOffset);
    void resetTransform();

    void drawLine(Vec2 a, Vec2 b, Color color, float thickness = 1.5f);
    void drawCircle(Vec2 center, float radius, Color color, float thickness = 2.0f);
    void fillCircle(Vec2 center, float radius, Color color);
    void drawGlowCircle(Vec2 center, float radius, Color color, float thickness = 2.0f);

    void drawRect(float x, float y, float w, float h, Color color, float thickness = 1.5f);
    void fillRect(float x, float y, float w, float h, Color color);
    void drawRoundedRect(float x, float y, float w, float h, float radius, Color color, float thickness = 1.5f);
    void fillRoundedRect(float x, float y, float w, float h, float radius, Color color);

    void drawPolygon(const std::vector<Vec2>& pts, Color stroke, float thickness = 2.0f,
                     Color fill = {0.0f, 0.0f, 0.0f, 0.0f}, bool glow = true);
    void drawRegularPolygon(Vec2 center, float radius, int sides, float angleRad,
                            Color stroke, float thickness = 2.0f,
                            Color fill = {0.0f, 0.0f, 0.0f, 0.0f}, bool glow = true);
    void drawBezier(Vec2 p0, Vec2 c1, Vec2 c2, Vec2 p1, Color color,
                    float thickness = 2.0f, bool glow = true);
    void drawClosedBlob(const std::vector<Vec2>& pts, Color stroke, float thickness = 2.0f,
                        Color fill = {0.0f, 0.0f, 0.0f, 0.0f}, bool glow = true);
    void drawAlienEye(Vec2 center, float radius, float lookAngle, float slitAspect,
                      Color rimColor, Color irisColor, Color pupilColor);

    void drawText(const std::wstring& text, float x, float y, float w, float h,
                  Color color, FontStyle style = FontStyle::Body,
                  TextAlign align = TextAlign::Left);

private:
    bool createDeviceResources();
    void discardDeviceResources();
    void updateViewportMetrics(uint32_t pixelWidth, uint32_t pixelHeight);
    ID2D1SolidColorBrush* getBrush(Color color);
    IDWriteTextFormat* getFormat(FontStyle style);

    HWND hwnd_ = nullptr;
    float scale_ = 1.0f;
    float offsetX_ = 0.0f;
    float offsetY_ = 0.0f;
    float dpiScale_ = 1.0f;
    Vec2 currentShake_{};

    Microsoft::WRL::ComPtr<ID2D1Factory> d2dFactory_;
    Microsoft::WRL::ComPtr<IDWriteFactory> dwriteFactory_;
    Microsoft::WRL::ComPtr<ID2D1HwndRenderTarget> target_;
    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush_;

    Microsoft::WRL::ComPtr<IDWriteTextFormat> fmtTitle_;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> fmtHeading_;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> fmtBody_;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> fmtSmall_;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> fmtHudLarge_;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> fmtHudSmall_;
};

} // namespace vb
