#pragma once
#include "OtterDX.h"
#include "Otter.h"
#include <string>
#include <memory>
#include <functional>
#include <unordered_map>

namespace Otter {

    namespace Graphics2D {

        namespace TextAlignment {
            enum Horizontal {
                Left = DWRITE_TEXT_ALIGNMENT_LEADING,
                Centers = DWRITE_TEXT_ALIGNMENT_CENTER,
                Right = DWRITE_TEXT_ALIGNMENT_TRAILING,
                Justified = DWRITE_TEXT_ALIGNMENT_JUSTIFIED
            };

            enum Vertical {
                Top = DWRITE_PARAGRAPH_ALIGNMENT_NEAR,
                Centerr = DWRITE_PARAGRAPH_ALIGNMENT_CENTER,
                Bottom = DWRITE_PARAGRAPH_ALIGNMENT_FAR
            };
        }

        namespace WordWrapping {
            enum Type {
                NoWrap = DWRITE_WORD_WRAPPING_NO_WRAP,
                Wrap = DWRITE_WORD_WRAPPING_WRAP,
                EmergencyBreak = DWRITE_WORD_WRAPPING_EMERGENCY_BREAK,
                WholeWord = DWRITE_WORD_WRAPPING_WHOLE_WORD,
                Character = DWRITE_WORD_WRAPPING_CHARACTER
            };
        }


        class Renderer {
        private:
            std::stack<D2D1_MATRIX_3X2_F> m_transformStack;
            std::unique_ptr<OtterD2::Context> m_d2dContext;
            HWND m_hwnd;
            bool m_initialized;
            UINT m_width, m_height;
            bool m_transparentMode;
            D2D1_COLOR_F m_transparentColor;
            D2D1_TEXT_ANTIALIAS_MODE m_textAntialiasMode; // 添加抗锯齿模式
 
            Microsoft::WRL::ComPtr<IDWriteFactory> m_writeFactory;
            std::unordered_map<uint32_t, Microsoft::WRL::ComPtr<ID2D1SolidColorBrush>> m_brushCache;
            std::unordered_map<std::wstring, Microsoft::WRL::ComPtr<IDWriteTextFormat>> m_textFormatCache;
            std::unordered_map<std::wstring, Microsoft::WRL::ComPtr<ID2D1Bitmap>> m_bitmapCache;
            std::unordered_map<std::wstring, Microsoft::WRL::ComPtr<IDWriteTextLayout>> m_textLayoutCache;

            uint32_t ColorToHash(const D2D1_COLOR_F& color) const;

        public:
            Renderer();
            ~Renderer();

        
            bool Initialize(OtterWindow* window);
            bool Initialize(HWND hwnd, UINT width, UINT height);
            void Cleanup();

      
            void EnableTransparency(bool enable, const D2D1_COLOR_F& transparentColor = D2D1::ColorF(0, 0, 0, 0)) {
                m_transparentMode = enable;
                m_transparentColor = transparentColor;

                if (enable && m_hwnd) {
                
                    Resize(m_width, m_height);
                }
            }

    
            void ClearTransparent() {
                if (m_initialized && m_transparentMode) {
                    m_d2dContext->DC()->Clear(D2D1::ColorF(0, 0, 0, 0));
                }
            }

        
            bool BeginFrame();
            bool EndFrame();

      
            ID2D1DeviceContext* GetDeviceContext() const;

       
            void DrawPoint(float x, float y, const D2D1_COLOR_F& color, float size = 1.0f);
            void DrawLine(float x1, float y1, float x2, float y2, const D2D1_COLOR_F& color, float strokeWidth = 1.0f);
            void DrawRect(float x, float y, float width, float height, const D2D1_COLOR_F& color, float strokeWidth = 1.0f);
            void DrawRect(const RECT& rect, const D2D1_COLOR_F& color, float strokeWidth = 1.0f);
            void FillRect(float x, float y, float width, float height, const D2D1_COLOR_F& color);
            void FillRect(const RECT& rect, const D2D1_COLOR_F& color);
            void DrawCircle(float centerX, float centerY, float radius, const D2D1_COLOR_F& color, float strokeWidth = 1.0f);
            void FillCircle(float centerX, float centerY, float radius, const D2D1_COLOR_F& color);
            void DrawEllipse(float centerX, float centerY, float radiusX, float radiusY, const D2D1_COLOR_F& color, float strokeWidth = 1.0f);
            void FillEllipse(float centerX, float centerY, float radiusX, float radiusY, const D2D1_COLOR_F& color);
            void DrawRoundedRect(float x, float y, float width, float height, float radius, const D2D1_COLOR_F& color, float strokeWidth = 1.0f);
            void FillRoundedRect(float x, float y, float width, float height, float radius, const D2D1_COLOR_F& color);
            void DrawPolygon(const std::vector<D2D1_POINT_2F>& points, const D2D1_COLOR_F& color, float strokeWidth = 1.0f);
            void FillPolygon(const std::vector<D2D1_POINT_2F>& points, const D2D1_COLOR_F& color);
            void DrawBezier(float x1, float y1, float x2, float y2, float cx1, float cy1, float cx2, float cy2, const D2D1_COLOR_F& color, float strokeWidth = 1.0f);

     
            void DrawText(const std::wstring& text, float x, float y, float width, float height, const D2D1_COLOR_F& color,
                const std::wstring& fontFamily = L"Arial", float fontSize = 12.0f,
                DWRITE_FONT_WEIGHT fontWeight = DWRITE_FONT_WEIGHT_NORMAL,
                DWRITE_FONT_STYLE fontStyle = DWRITE_FONT_STYLE_NORMAL,
                DWRITE_TEXT_ALIGNMENT textAlignment = DWRITE_TEXT_ALIGNMENT_LEADING,
                D2D1_TEXT_ANTIALIAS_MODE antialiasMode = D2D1_TEXT_ANTIALIAS_MODE_DEFAULT);

            // 便捷方法：启用文本抗锯齿
            void EnableTextAntialiasing(bool enable = true) {
                SetTextAntialiasMode(enable ?
                    D2D1_TEXT_ANTIALIAS_MODE_CLEARTYPE :
                    D2D1_TEXT_ANTIALIAS_MODE_ALIASED);
            }

            // 便捷方法：禁用文本抗锯齿（用于颜色键透明）
            void DisableTextAntialiasing() {
                SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_ALIASED);
            }

            // 设置 ClearType 抗锯齿
            void SetTextClearTypeAntialiasing() {
                SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_CLEARTYPE);
            }

            // 设置灰度抗锯齿
            void SetTextGrayscaleAntialiasing() {
                SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
            }
          
            void DrawTextLayout(const std::wstring& text, float x, float y, float width, float height,
                const D2D1_COLOR_F& color, IDWriteTextFormat* textFormat = nullptr);

            void DrawTextLayout(const std::wstring& text, float x, float y, float width, float height,
                const D2D1_COLOR_F& color, const std::wstring& fontFamily, float fontSize,
                DWRITE_FONT_WEIGHT fontWeight = DWRITE_FONT_WEIGHT_NORMAL,
                DWRITE_FONT_STYLE fontStyle = DWRITE_FONT_STYLE_NORMAL,
                DWRITE_TEXT_ALIGNMENT textAlignment = DWRITE_TEXT_ALIGNMENT_LEADING,
                DWRITE_PARAGRAPH_ALIGNMENT paragraphAlignment = DWRITE_PARAGRAPH_ALIGNMENT_NEAR,
                DWRITE_WORD_WRAPPING wordWrapping = DWRITE_WORD_WRAPPING_WRAP);

        
            Microsoft::WRL::ComPtr<IDWriteTextLayout> CreateTextLayout(const std::wstring& text,
                float maxWidth, float maxHeight, IDWriteTextFormat* textFormat);

            Microsoft::WRL::ComPtr<IDWriteTextLayout> CreateTextLayout(const std::wstring& text,
                float maxWidth, float maxHeight, const std::wstring& fontFamily, float fontSize,
                DWRITE_FONT_WEIGHT fontWeight = DWRITE_FONT_WEIGHT_NORMAL,
                DWRITE_FONT_STYLE fontStyle = DWRITE_FONT_STYLE_NORMAL,
                DWRITE_TEXT_ALIGNMENT textAlignment = DWRITE_TEXT_ALIGNMENT_LEADING,
                DWRITE_PARAGRAPH_ALIGNMENT paragraphAlignment = DWRITE_PARAGRAPH_ALIGNMENT_NEAR,
                DWRITE_WORD_WRAPPING wordWrapping = DWRITE_WORD_WRAPPING_WRAP);

   
            void DrawTextLayout(IDWriteTextLayout* textLayout, float x, float y, const D2D1_COLOR_F& color);

           
            D2D1_SIZE_F MeasureText(const std::wstring& text, float maxWidth, float maxHeight,
                IDWriteTextFormat* textFormat = nullptr);
            D2D1_SIZE_F MeasureTextLayout(IDWriteTextLayout* textLayout);

            
            void SetTextFormatProperties(IDWriteTextFormat* textFormat,
                DWRITE_TEXT_ALIGNMENT textAlignment = DWRITE_TEXT_ALIGNMENT_LEADING,
                DWRITE_PARAGRAPH_ALIGNMENT paragraphAlignment = DWRITE_PARAGRAPH_ALIGNMENT_NEAR,
                DWRITE_WORD_WRAPPING wordWrapping = DWRITE_WORD_WRAPPING_WRAP,
                DWRITE_READING_DIRECTION readingDirection = DWRITE_READING_DIRECTION_LEFT_TO_RIGHT,
                DWRITE_FLOW_DIRECTION flowDirection = DWRITE_FLOW_DIRECTION_TOP_TO_BOTTOM);

    
            bool SetFontFallback(const std::wstring& primaryFont,
                const std::vector<std::wstring>& fallbackFonts);
            Microsoft::WRL::ComPtr<IDWriteFontCollection> GetSystemFontCollection();

            void DrawGeometry(ID2D1Geometry* geometry, const D2D1_COLOR_F& color, float strokeWidth = 1.0f);
            void FillGeometry(ID2D1Geometry* geometry, const D2D1_COLOR_F& color);

            void DrawBitmap(ID2D1Bitmap* bitmap, float x, float y, float opacity = 1.0f);
            void DrawBitmap(ID2D1Bitmap* bitmap, float x, float y, float width, float height, float opacity = 1.0f);
            void DrawBitmap(ID2D1Bitmap* bitmap, const RECT& destRect, float opacity = 1.0f);
            void DrawBitmap(ID2D1Bitmap* bitmap, const RECT& destRect, const RECT& sourceRect, float opacity = 1.0f);

 
            void FillRectWithLinearGradient(float x, float y, float width, float height,
                const std::vector<D2D1_GRADIENT_STOP>& stops,
                D2D1_POINT_2F startPoint, D2D1_POINT_2F endPoint);
            void FillRectWithRadialGradient(float x, float y, float width, float height,
                const std::vector<D2D1_GRADIENT_STOP>& stops,
                D2D1_POINT_2F center, D2D1_POINT_2F gradientOrigin,
                float radiusX, float radiusY);


            void PushTransform();
            void PopTransform();
            void Translate(float x, float y);
            void Rotate(float angle); 
            void RotateRadians(float angle); 
            void Scale(float scaleX, float scaleY);
            void ResetTransform();


            void PushLayer(const D2D1_RECT_F& bounds);
            void PopLayer();

 
            void PushClip(const D2D1_RECT_F& clipRect);
            void PopClip();


            ID2D1SolidColorBrush* CreateSolidColorBrush(const D2D1_COLOR_F& color);
            ID2D1Bitmap* CreateBitmapFromFile(const std::wstring& filePath);
            ID2D1Bitmap* CreateBitmapFromResource(int resourceId);
            ID2D1Bitmap* CreateBitmapFromMemory(const void* data, UINT width, UINT height, UINT stride);
            IDWriteTextFormat* CreateTextFormat(const std::wstring& fontFamily, float fontSize,
                DWRITE_FONT_WEIGHT fontWeight = DWRITE_FONT_WEIGHT_NORMAL,
                DWRITE_FONT_STYLE fontStyle = DWRITE_FONT_STYLE_NORMAL);


            bool IsInitialized() const { return m_initialized; }
            UINT GetWidth() const { return m_width; }
            UINT GetHeight() const { return m_height; }
            void Resize(UINT width, UINT height);

 
            void Clear(const D2D1_COLOR_F& color = D2D1::ColorF(D2D1::ColorF::White));
            void Flush();


            D2D1_COLOR_F RGBToColorF(BYTE r, BYTE g, BYTE b, BYTE a = 255);
            D2D1_COLOR_F HSLToColorF(float h, float s, float l, float a = 1.0f);
            D2D1_COLOR_F HexToColorF(const std::wstring& hexColor);


            void HandleResize(UINT width, UINT height);
            bool CanRender() const { return m_initialized && m_d2dContext != nullptr; }

            bool LoadBitmapFromFile(const std::wstring& filePath, const std::wstring& cacheKey = L"");
            bool DrawCachedBitmap(const std::wstring& cacheKey, float x, float y, float opacity = 1.0f);
            bool DrawCachedBitmap(const std::wstring& cacheKey, float x, float y, float width, float height, float opacity = 1.0f);
            void UnloadBitmap(const std::wstring& cacheKey);
            void ClearBitmapCache();
            ID2D1Bitmap* GetCachedBitmap(const std::wstring& cacheKey);
            // 设置文本抗锯齿模式
            void SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE mode) {
                m_textAntialiasMode = mode;
                if (m_initialized && m_d2dContext) {
                    m_d2dContext->DC()->SetTextAntialiasMode(mode);
                }
            }

            D2D1_TEXT_ANTIALIAS_MODE GetTextAntialiasMode() const {
                return m_textAntialiasMode;
            }
        };


        namespace Colors {
            inline D2D1_COLOR_F Black() { return D2D1::ColorF(D2D1::ColorF::Black); }
            inline D2D1_COLOR_F White() { return D2D1::ColorF(D2D1::ColorF::White); }
            inline D2D1_COLOR_F Red() { return D2D1::ColorF(D2D1::ColorF::Red); }
            inline D2D1_COLOR_F Green() { return D2D1::ColorF(D2D1::ColorF::Green); }
            inline D2D1_COLOR_F Blue() { return D2D1::ColorF(D2D1::ColorF::Blue); }
            inline D2D1_COLOR_F Yellow() { return D2D1::ColorF(D2D1::ColorF::Yellow); }
            inline D2D1_COLOR_F Cyan() { return D2D1::ColorF(D2D1::ColorF::Cyan); }
            inline D2D1_COLOR_F Magenta() { return D2D1::ColorF(D2D1::ColorF::Magenta); }
            inline D2D1_COLOR_F Transparent() { return D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.0f); }
            inline D2D1_COLOR_F Gray() { return D2D1::ColorF(D2D1::ColorF::Gray); }
            inline D2D1_COLOR_F LightGray() { return D2D1::ColorF(0.8f, 0.8f, 0.8f, 1.0f); }
            inline D2D1_COLOR_F DarkGray() { return D2D1::ColorF(0.2f, 0.2f, 0.2f, 1.0f); }
            inline D2D1_COLOR_F Purple() { return D2D1::ColorF(0.5f, 0.0f, 0.5f, 1.0f); }
            inline D2D1_COLOR_F DarkGreen() { return D2D1::ColorF(0.0f, 0.39f, 0.0f, 1.0f); }
            inline D2D1_COLOR_F Orange() { return D2D1::ColorF(1.0f, 0.65f, 0.0f, 1.0f); }
            inline D2D1_COLOR_F Brown() { return D2D1::ColorF(0.65f, 0.16f, 0.16f, 1.0f); }
            inline D2D1_COLOR_F Pink() { return D2D1::ColorF(1.0f, 0.75f, 0.79f, 1.0f); }
            inline D2D1_COLOR_F Gold() { return D2D1::ColorF(1.0f, 0.84f, 0.0f, 1.0f); }
            inline D2D1_COLOR_F Silver() { return D2D1::ColorF(0.75f, 0.75f, 0.75f, 1.0f); }
			inline D2D1_COLOR_F DarkBlue() { return D2D1::ColorF(0.0f, 0.0f, 0.55f, 1.0f); }
			inline D2D1_COLOR_F DarkRed() { return D2D1::ColorF(0.55f, 0.0f, 0.0f, 1.0f); }
			inline D2D1_COLOR_F DarkPurple() { return D2D1::ColorF(0.4f, 0.0f, 0.4f, 1.0f); }
			inline D2D1_COLOR_F DarkOrange() { return D2D1::ColorF(1.0f, 0.55f, 0.0f, 1.0f); }
			inline D2D1_COLOR_F DarkCyan() { return D2D1::ColorF(0.0f, 0.55f, 0.55f, 1.0f); }
            inline D2D1_COLOR_F LightBlue() {   return D2D1::ColorF(D2D1::ColorF::LightBlue);}
            inline D2D1_COLOR_F Lime() { return D2D1::ColorF(0.0f, 1.0f, 0.0f, 1.0f); }
			inline D2D1_COLOR_F LightGreen() { return D2D1::ColorF(0.56f, 0.93f, 0.56f, 1.0f); }
			inline D2D1_COLOR_F DarkMagenta() { return D2D1::ColorF(0.55f, 0.0f, 0.55f, 1.0f); }
        }

      
        D2D1_COLOR_F RGBToColorF(BYTE r, BYTE g, BYTE b, BYTE a = 255);
        D2D1_COLOR_F HSLToColorF(float h, float s, float l, float a = 1.0f);
        D2D1_COLOR_F HexToColorF(const std::wstring& hexColor);

        
        class DrawingContext {
        private:
            Renderer* m_renderer;

        public:
            DrawingContext(Renderer* renderer) : m_renderer(renderer) {}

            // ¿ìËÙ»æÖÆ·½·¨
            void FillBackground(const D2D1_COLOR_F& color) { m_renderer->Clear(color); }
            void DrawBorder(float thickness, const D2D1_COLOR_F& color) {
                m_renderer->DrawRect(0, 0, (float)m_renderer->GetWidth(), (float)m_renderer->GetHeight(), color, thickness);
            }

            void Text(const std::wstring& text, float x, float y, const D2D1_COLOR_F& color,
                const std::wstring& fontFamily = L"Arial", float fontSize = 12.0f) {
                m_renderer->DrawText(text, x, y, 1000, 100, color, fontFamily, fontSize);
            }

            void Button(float x, float y, float width, float height, const std::wstring& text,
                const D2D1_COLOR_F& bgColor = Colors::LightGray(),
                const D2D1_COLOR_F& textColor = Colors::Black()) {
                m_renderer->FillRoundedRect(x, y, width, height, 5, bgColor);
                m_renderer->DrawRoundedRect(x, y, width, height, 5, Colors::DarkGray(), 2);
                m_renderer->DrawText(text, x, y, width, height, textColor, L"Arial", 12,
                    DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL,
                    DWRITE_TEXT_ALIGNMENT_CENTER);
            }
        };

    } // namespace Graphics2D
} // namespace Otter


namespace EasingFunctions {

    inline float easeOutQuad(float t) {
        return 1 - (1 - t) * (1 - t);
    }


    inline float easeOutCubic(float t) {
        return 1 - pow(1 - t, 3);
    }


    inline float easeOutExpo(float t) {
        return t == 1 ? 1 : 1 - pow(2, -10 * t);
    }


    inline float easeOutBack(float t) {
        const float c1 = 1.70158f;
        const float c3 = c1 + 1;
        return 1 + c3 * pow(t - 1, 3) + c1 * pow(t - 1, 2);
    }


    inline float easeOutElastic(float t) {
        const float c4 = (2 * 3.14159265358979323846f) / 3;
        return t == 0 ? 0 : t == 1 ? 1 : pow(2, -10 * t) * sin((t * 10 - 0.75f) * c4) + 1;
    }


    inline float easeInOutQuad(float t) {
        return t < 0.5 ? 2 * t * t : 1 - pow(-2 * t + 2, 2) / 2;
    }


    inline float linear(float t) {
        return t;
    }
}


class AdvancedSmoothTransition {
private:
    struct BarAnimation {
        float currentHeight;
        float targetHeight;
        float startHeight;
        float animationTime;
        float duration;
        bool isAnimating;

        BarAnimation() : currentHeight(0), targetHeight(0), startHeight(0),
            animationTime(0), duration(0.3f), isAnimating(false) {
        }
    };

    std::vector<BarAnimation> bars;
    std::function<float(float)> easingFunction; 

public:
    AdvancedSmoothTransition(int size, std::function<float(float)> easingFunc = EasingFunctions::easeOutCubic)
        : easingFunction(easingFunc) {
        bars.resize(size);
    }


    void updateTargets(const std::vector<float>& newTargets) {
        if (newTargets.size() != bars.size()) {
            bars.resize(newTargets.size());
        }

        for (size_t i = 0; i < newTargets.size(); ++i) {
            if (std::abs(newTargets[i] - bars[i].targetHeight) > 0.01f) {
                
                bars[i].startHeight = bars[i].currentHeight;
                bars[i].targetHeight = newTargets[i];
                bars[i].animationTime = 0.0f;
                bars[i].isAnimating = true;
            }
        }
    }


    void update(float deltaTime) {
        for (auto& bar : bars) {
            if (bar.isAnimating) {
                bar.animationTime += deltaTime;
                float progress = std::fmin(bar.animationTime / bar.duration, 1.0f);
                float easedProgress = easingFunction(progress);

                bar.currentHeight = bar.startHeight + (bar.targetHeight - bar.startHeight) * easedProgress;

                if (progress >= 1.0f) {
                    bar.isAnimating = false;
                    bar.currentHeight = bar.targetHeight; 
                }
            }
        }
    }


    const std::vector<float> getCurrentHeights() const {
        std::vector<float> heights;
        for (const auto& bar : bars) {
            heights.push_back(bar.currentHeight);
        }
        return heights;
    }

    void setEasingFunction(std::function<float(float)> easingFunc) {
        easingFunction = easingFunc;
    }

    void setDuration(float duration) {
        for (auto& bar : bars) {
            bar.duration = duration;
        }
    }

    bool isAnimating() const {
        for (const auto& bar : bars) {
            if (bar.isAnimating) return true;
        }
        return false;
    }

    
    void reset() {
        for (auto& bar : bars) {
            bar.currentHeight = 0;
            bar.targetHeight = 0;
            bar.startHeight = 0;
            bar.animationTime = 0;
            bar.isAnimating = false;
        }
    }
};


class SimpleSmoothTransition {
private:
    std::vector<float> currentValues;
    std::vector<float> targetValues;
    float smoothingFactor;

public:
    SimpleSmoothTransition(int size, float smoothing = 0.15f)
        : currentValues(size, 0.0f), targetValues(size, 0.0f), smoothingFactor(smoothing) {
    }

    void updateTargets(const std::vector<float>& newTargets) {
        if (newTargets.size() != targetValues.size()) {
            targetValues.resize(newTargets.size(), 0.0f);
            currentValues.resize(newTargets.size(), 0.0f);
        }
        targetValues = newTargets;
    }

    void update() {
        for (size_t i = 0; i < currentValues.size(); ++i) {
            
            currentValues[i] = currentValues[i] + (targetValues[i] - currentValues[i]) * smoothingFactor;

           
            if (std::abs(currentValues[i] - targetValues[i]) < 0.001f) {
                currentValues[i] = targetValues[i];
            }
        }
    }

    const std::vector<float>& getCurrentValues() const {
        return currentValues;
    }

    void setSmoothingFactor(float factor) {
        smoothingFactor = std::fmax(0.01f, std::fmin(0.99f, factor));
    }
};