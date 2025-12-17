#include "Otter2D.h"
#include <wincodec.h>  // WIC ͼ��֧��
#include <algorithm>   // std::min, std::max
#include <cmath>       // ��ѧ����

#pragma comment(lib, "windowscodecs.lib")

namespace Otter {
    namespace Graphics2D {

        // Renderer ʵ��
        Renderer::Renderer()
            : m_hwnd(nullptr)
            , m_initialized(false)
            , m_width(0)
            , m_height(0)
            , m_textAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_DEFAULT) // Ĭ��ʹ�ÿ����
        {
        }

        Renderer::~Renderer() {
            Cleanup();
        }

        bool Renderer::Initialize(OtterWindow* window) {
            if (!window || !window->GetHwnd()) return false;
            return Initialize(window->GetHwnd(), window->GetWide(), window->GetTall());
        }

        bool Renderer::Initialize(HWND hwnd, UINT width, UINT height) {
            if (m_initialized) Cleanup();

            // ȷ�� COM �ѳ�ʼ��
            HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
            if (FAILED(hr) && hr != RPC_E_CHANGED_MODE) {
                std::cout << "COM initialization failed: " << std::hex << hr << std::endl;
                // �������ԣ���ֱ�ӷ���
            }

            m_hwnd = hwnd;
            m_width = width;
            m_height = height;

            // �ȳ�ʼ�� D2D �������
            hr = OtterD2::Init();
            if (FAILED(hr)) {
                std::cout << "D2D global init failed: " << std::hex << hr << std::endl;
                // �������Դ���������
            }

            // ���� D2D ������
            m_d2dContext = std::make_unique<OtterD2::Context>();

            // �޸�����γ��Դ���������
            for (int attempt = 0; attempt < 3; attempt++) {
                hr = m_d2dContext->Create(hwnd, width, height);
                if (SUCCEEDED(hr)) break;

                // �ȴ�һС��ʱ�������
                Sleep(100);
            }

            if (FAILED(hr)) {
                std::cout << "D2D Context creation failed after retries: " << std::hex << hr << std::endl;
                Cleanup();
                return false;
            }

            // ���� DWrite ����
            hr = DWriteCreateFactory(
                DWRITE_FACTORY_TYPE_SHARED,
                __uuidof(IDWriteFactory),
                reinterpret_cast<IUnknown**>(m_writeFactory.GetAddressOf())
            );

            if (FAILED(hr)) {
                std::cout << "DWrite factory creation failed: " << std::hex << hr << std::endl;
                // ��ʹû��DWrite��Ҳ����ʹ�û���D2D����
            }

            m_initialized = true;
            std::cout << "D2D Renderer initialized successfully!" << std::endl;
            return true;
        }

        void Renderer::Cleanup() {
            m_brushCache.clear();
            m_textFormatCache.clear();
            m_writeFactory.Reset();
            m_d2dContext.reset();
            m_initialized = false;
        }

        bool Renderer::BeginFrame() {
            if (!m_initialized || !m_d2dContext) return false;

            HRESULT hr = m_d2dContext->BeginDraw();
            return SUCCEEDED(hr);
        }

        bool Renderer::EndFrame() {
            if (!m_initialized || !m_d2dContext) return false;

            HRESULT hr = m_d2dContext->EndDraw();
            return SUCCEEDED(hr);
        }

        ID2D1DeviceContext* Renderer::GetDeviceContext() const {
            return m_initialized ? m_d2dContext->DC() : nullptr;
        }

        uint32_t Renderer::ColorToHash(const D2D1_COLOR_F& color) const {
            // ����ɫת��Ϊ32λ��ϣֵ
            uint32_t r = static_cast<uint32_t>(color.r * 255.0f);
            uint32_t g = static_cast<uint32_t>(color.g * 255.0f);
            uint32_t b = static_cast<uint32_t>(color.b * 255.0f);
            uint32_t a = static_cast<uint32_t>(color.a * 255.0f);

            return (a << 24) | (r << 16) | (g << 8) | b;
        }

        // �������ƺ���ʵ��
        void Renderer::DrawPoint(float x, float y, const D2D1_COLOR_F& color, float size) {
            if (!m_initialized) return;

            ID2D1SolidColorBrush* brush = CreateSolidColorBrush(color);
            if (brush) {
                D2D1_ELLIPSE ellipse = D2D1::Ellipse(D2D1::Point2F(x, y), size / 2, size / 2);
                m_d2dContext->DC()->FillEllipse(ellipse, brush);
            }
        }

        void Renderer::DrawLine(float x1, float y1, float x2, float y2, const D2D1_COLOR_F& color, float strokeWidth) {
            if (!m_initialized) return;

            ID2D1SolidColorBrush* brush = CreateSolidColorBrush(color);
            if (brush) {
                m_d2dContext->DC()->DrawLine(
                    D2D1::Point2F(x1, y1),
                    D2D1::Point2F(x2, y2),
                    brush,
                    strokeWidth
                );
            }
        }

        void Renderer::DrawRect(float x, float y, float width, float height, const D2D1_COLOR_F& color, float strokeWidth) {
            if (!m_initialized) return;

            ID2D1SolidColorBrush* brush = CreateSolidColorBrush(color);
            if (brush) {
                D2D1_RECT_F rect = D2D1::RectF(x, y, x + width, y + height);
                m_d2dContext->DC()->DrawRectangle(rect, brush, strokeWidth);
            }
        }

        void Renderer::DrawRect(const RECT& rect, const D2D1_COLOR_F& color, float strokeWidth) {
            DrawRect(static_cast<float>(rect.left), static_cast<float>(rect.top),
                static_cast<float>(rect.right - rect.left), static_cast<float>(rect.bottom - rect.top),
                color, strokeWidth);
        }

        void Renderer::FillRect(float x, float y, float width, float height, const D2D1_COLOR_F& color) {
            if (!m_initialized) return;

            ID2D1SolidColorBrush* brush = CreateSolidColorBrush(color);
            if (brush) {
                D2D1_RECT_F rect = D2D1::RectF(x, y, x + width, y + height);
                m_d2dContext->DC()->FillRectangle(rect, brush);
            }
        }

        void Renderer::FillRect(const RECT& rect, const D2D1_COLOR_F& color) {
            FillRect(static_cast<float>(rect.left), static_cast<float>(rect.top),
                static_cast<float>(rect.right - rect.left), static_cast<float>(rect.bottom - rect.top),
                color);
        }

        void Renderer::DrawCircle(float centerX, float centerY, float radius, const D2D1_COLOR_F& color, float strokeWidth) {
            if (!m_initialized) return;

            ID2D1SolidColorBrush* brush = CreateSolidColorBrush(color);
            if (brush) {
                D2D1_ELLIPSE ellipse = D2D1::Ellipse(D2D1::Point2F(centerX, centerY), radius, radius);
                m_d2dContext->DC()->DrawEllipse(ellipse, brush, strokeWidth);
            }
        }

        void Renderer::FillCircle(float centerX, float centerY, float radius, const D2D1_COLOR_F& color) {
            if (!m_initialized) return;

            ID2D1SolidColorBrush* brush = CreateSolidColorBrush(color);
            if (brush) {
                D2D1_ELLIPSE ellipse = D2D1::Ellipse(D2D1::Point2F(centerX, centerY), radius, radius);
                m_d2dContext->DC()->FillEllipse(ellipse, brush);
            }
        }

        void Renderer::DrawEllipse(float centerX, float centerY, float radiusX, float radiusY, const D2D1_COLOR_F& color, float strokeWidth) {
            if (!m_initialized) return;

            ID2D1SolidColorBrush* brush = CreateSolidColorBrush(color);
            if (brush) {
                D2D1_ELLIPSE ellipse = D2D1::Ellipse(D2D1::Point2F(centerX, centerY), radiusX, radiusY);
                m_d2dContext->DC()->DrawEllipse(ellipse, brush, strokeWidth);
            }
        }

        void Renderer::FillEllipse(float centerX, float centerY, float radiusX, float radiusY, const D2D1_COLOR_F& color) {
            if (!m_initialized) return;

            ID2D1SolidColorBrush* brush = CreateSolidColorBrush(color);
            if (brush) {
                D2D1_ELLIPSE ellipse = D2D1::Ellipse(D2D1::Point2F(centerX, centerY), radiusX, radiusY);
                m_d2dContext->DC()->FillEllipse(ellipse, brush);
            }
        }

        void Renderer::DrawRoundedRect(float x, float y, float width, float height, float radius, const D2D1_COLOR_F& color, float strokeWidth) {
            if (!m_initialized) return;

            ID2D1SolidColorBrush* brush = CreateSolidColorBrush(color);
            if (brush) {
                D2D1_ROUNDED_RECT roundedRect = D2D1::RoundedRect(
                    D2D1::RectF(x, y, x + width, y + height),
                    radius, radius
                );
                m_d2dContext->DC()->DrawRoundedRectangle(roundedRect, brush, strokeWidth);
            }
        }

        void Renderer::FillRoundedRect(float x, float y, float width, float height, float radius, const D2D1_COLOR_F& color) {
            if (!m_initialized) return;

            ID2D1SolidColorBrush* brush = CreateSolidColorBrush(color);
            if (brush) {
                D2D1_ROUNDED_RECT roundedRect = D2D1::RoundedRect(
                    D2D1::RectF(x, y, x + width, y + height),
                    radius, radius
                );
                m_d2dContext->DC()->FillRoundedRectangle(roundedRect, brush);
            }
        }

        void Renderer::DrawPolygon(const std::vector<D2D1_POINT_2F>& points, const D2D1_COLOR_F& color, float strokeWidth) {
            if (!m_initialized || points.size() < 2) return;

            ID2D1SolidColorBrush* brush = CreateSolidColorBrush(color);
            if (!brush) return;

            // ����·������
            ComPtr<ID2D1PathGeometry> geometry;
            HRESULT hr = m_d2dContext->Factory()->CreatePathGeometry(geometry.GetAddressOf());
            if (FAILED(hr)) return;

            ComPtr<ID2D1GeometrySink> sink;
            hr = geometry->Open(sink.GetAddressOf());
            if (FAILED(hr)) return;

            sink->BeginFigure(points[0], D2D1_FIGURE_BEGIN_HOLLOW);
            for (size_t i = 1; i < points.size(); ++i) {
                sink->AddLine(points[i]);
            }
            sink->EndFigure(D2D1_FIGURE_END_CLOSED);
            sink->Close();

            m_d2dContext->DC()->DrawGeometry(geometry.Get(), brush, strokeWidth);
        }

        void Renderer::FillPolygon(const std::vector<D2D1_POINT_2F>& points, const D2D1_COLOR_F& color) {
            if (!m_initialized || points.size() < 3) return;

            ID2D1SolidColorBrush* brush = CreateSolidColorBrush(color);
            if (!brush) return;

            // ����·������
            ComPtr<ID2D1PathGeometry> geometry;
            HRESULT hr = m_d2dContext->Factory()->CreatePathGeometry(geometry.GetAddressOf());
            if (FAILED(hr)) return;

            ComPtr<ID2D1GeometrySink> sink;
            hr = geometry->Open(sink.GetAddressOf());
            if (FAILED(hr)) return;

            sink->BeginFigure(points[0], D2D1_FIGURE_BEGIN_FILLED);
            for (size_t i = 1; i < points.size(); ++i) {
                sink->AddLine(points[i]);
            }
            sink->EndFigure(D2D1_FIGURE_END_CLOSED);
            sink->Close();

            m_d2dContext->DC()->FillGeometry(geometry.Get(), brush);
        }

        void Renderer::DrawBezier(float x1, float y1, float x2, float y2, float cx1, float cy1, float cx2, float cy2, const D2D1_COLOR_F& color, float strokeWidth) {
            if (!m_initialized) return;

            ID2D1SolidColorBrush* brush = CreateSolidColorBrush(color);
            if (!brush) return;

            // ����·������
            ComPtr<ID2D1PathGeometry> geometry;
            HRESULT hr = m_d2dContext->Factory()->CreatePathGeometry(geometry.GetAddressOf());
            if (FAILED(hr)) return;

            ComPtr<ID2D1GeometrySink> sink;
            hr = geometry->Open(sink.GetAddressOf());
            if (FAILED(hr)) return;

            sink->BeginFigure(D2D1::Point2F(x1, y1), D2D1_FIGURE_BEGIN_HOLLOW);
            sink->AddBezier(D2D1::BezierSegment(
                D2D1::Point2F(cx1, cy1),
                D2D1::Point2F(cx2, cy2),
                D2D1::Point2F(x2, y2)
            ));
            sink->EndFigure(D2D1_FIGURE_END_OPEN);
            sink->Close();

            m_d2dContext->DC()->DrawGeometry(geometry.Get(), brush, strokeWidth);
        }

        void Renderer::DrawText(const std::wstring& text, float x, float y, float width, float height, const D2D1_COLOR_F& color,
            const std::wstring& fontFamily, float fontSize,
            DWRITE_FONT_WEIGHT fontWeight, DWRITE_FONT_STYLE fontStyle,
            DWRITE_TEXT_ALIGNMENT textAlignment,
            D2D1_TEXT_ANTIALIAS_MODE antialiasMode) {

            if (!m_initialized || text.empty()) return;

            // ���浱ǰ���������
            D2D1_TEXT_ANTIALIAS_MODE oldMode = m_textAntialiasMode;

            // �����µĿ����ģʽ
            if (antialiasMode != D2D1_TEXT_ANTIALIAS_MODE_DEFAULT) {
                SetTextAntialiasMode(antialiasMode);
            }

            ID2D1SolidColorBrush* brush = CreateSolidColorBrush(color);
            if (!brush) return;

            // �������ָ�ʽ
            ComPtr<IDWriteTextFormat> textFormat;
            HRESULT hr = m_writeFactory->CreateTextFormat(
                fontFamily.c_str(),
                nullptr,
                fontWeight,
                fontStyle,
                DWRITE_FONT_STRETCH_NORMAL,
                fontSize,
                L"", // locale
                textFormat.GetAddressOf()
            );

            if (FAILED(hr)) return;

            textFormat->SetTextAlignment(textAlignment);
            textFormat->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_NEAR);

            D2D1_RECT_F layoutRect = D2D1::RectF(x, y, x + width, y + height);
            m_d2dContext->DC()->DrawTextW(
                text.c_str(),
                static_cast<UINT32>(text.length()),
                textFormat.Get(),
                layoutRect,
                brush
            );

            // �ָ�ԭ���Ŀ��������
            if (antialiasMode != D2D1_TEXT_ANTIALIAS_MODE_DEFAULT) {
                SetTextAntialiasMode(oldMode);
            }
        }

        void Renderer::DrawGeometry(ID2D1Geometry* geometry, const D2D1_COLOR_F& color, float strokeWidth) {
            if (!m_initialized || !geometry) return;

            ID2D1SolidColorBrush* brush = CreateSolidColorBrush(color);
            if (brush) {
                m_d2dContext->DC()->DrawGeometry(geometry, brush, strokeWidth);
            }
        }

        void Renderer::FillGeometry(ID2D1Geometry* geometry, const D2D1_COLOR_F& color) {
            if (!m_initialized || !geometry) return;

            ID2D1SolidColorBrush* brush = CreateSolidColorBrush(color);
            if (brush) {
                m_d2dContext->DC()->FillGeometry(geometry, brush);
            }
        }

        void Renderer::DrawBitmap(ID2D1Bitmap* bitmap, float x, float y, float opacity) {
            if (!m_initialized || !bitmap) return;

            D2D1_SIZE_F size = bitmap->GetSize();
            DrawBitmap(bitmap, x, y, size.width, size.height, opacity);
        }

        void Renderer::DrawBitmap(ID2D1Bitmap* bitmap, float x, float y, float width, float height, float opacity) {
            if (!m_initialized || !bitmap) return;

            D2D1_RECT_F destRect = D2D1::RectF(x, y, x + width, y + height);
            m_d2dContext->DC()->DrawBitmap(bitmap, destRect, opacity);
        }

        void Renderer::DrawBitmap(ID2D1Bitmap* bitmap, const RECT& destRect, float opacity) {
            DrawBitmap(bitmap,
                static_cast<float>(destRect.left),
                static_cast<float>(destRect.top),
                static_cast<float>(destRect.right - destRect.left),
                static_cast<float>(destRect.bottom - destRect.top),
                opacity);
        }

        void Renderer::DrawBitmap(ID2D1Bitmap* bitmap, const RECT& destRect, const RECT& sourceRect, float opacity) {
            if (!m_initialized || !bitmap) return;

            D2D1_RECT_F dest = D2D1::RectF(
                static_cast<float>(destRect.left),
                static_cast<float>(destRect.top),
                static_cast<float>(destRect.right),
                static_cast<float>(destRect.bottom)
            );

            D2D1_RECT_F source = D2D1::RectF(
                static_cast<float>(sourceRect.left),
                static_cast<float>(sourceRect.top),
                static_cast<float>(sourceRect.right),
                static_cast<float>(sourceRect.bottom)
            );

            m_d2dContext->DC()->DrawBitmap(bitmap, dest, opacity, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR, source);
        }

        void Renderer::FillRectWithLinearGradient(float x, float y, float width, float height,
            const std::vector<D2D1_GRADIENT_STOP>& stops,
            D2D1_POINT_2F startPoint, D2D1_POINT_2F endPoint) {
            if (!m_initialized || stops.empty()) return;

            // ��������ֹͣ�㼯��
            ComPtr<ID2D1GradientStopCollection> stopCollection;
            HRESULT hr = m_d2dContext->DC()->CreateGradientStopCollection(
                stops.data(),
                static_cast<UINT32>(stops.size()),
                stopCollection.GetAddressOf()
            );

            if (FAILED(hr)) return;

            // �������Խ��仭��
            ComPtr<ID2D1LinearGradientBrush> gradientBrush;
            hr = m_d2dContext->DC()->CreateLinearGradientBrush(
                D2D1::LinearGradientBrushProperties(startPoint, endPoint),
                stopCollection.Get(),
                gradientBrush.GetAddressOf()
            );

            if (FAILED(hr)) return;

            // ���ƾ���
            D2D1_RECT_F rect = D2D1::RectF(x, y, x + width, y + height);
            m_d2dContext->DC()->FillRectangle(rect, gradientBrush.Get());
        }

        void Renderer::FillRectWithRadialGradient(float x, float y, float width, float height,
            const std::vector<D2D1_GRADIENT_STOP>& stops,
            D2D1_POINT_2F center, D2D1_POINT_2F gradientOrigin,
            float radiusX, float radiusY) {
            if (!m_initialized || stops.empty()) return;

            // ��������ֹͣ�㼯��
            ComPtr<ID2D1GradientStopCollection> stopCollection;
            HRESULT hr = m_d2dContext->DC()->CreateGradientStopCollection(
                stops.data(),
                static_cast<UINT32>(stops.size()),
                stopCollection.GetAddressOf()
            );

            if (FAILED(hr)) return;

            // �������򽥱仭��
            ComPtr<ID2D1RadialGradientBrush> gradientBrush;
            hr = m_d2dContext->DC()->CreateRadialGradientBrush(
                D2D1::RadialGradientBrushProperties(center, gradientOrigin, radiusX, radiusY),
                stopCollection.Get(),
                gradientBrush.GetAddressOf()
            );

            if (FAILED(hr)) return;

            // ���ƾ���
            D2D1_RECT_F rect = D2D1::RectF(x, y, x + width, y + height);
            m_d2dContext->DC()->FillRectangle(rect, gradientBrush.Get());
        }

        // �任����
        void Renderer::PushTransform() {
            if (m_initialized) {
                // ���浱ǰ�任��ջ��
                D2D1_MATRIX_3X2_F currentTransform;
                m_d2dContext->DC()->GetTransform(&currentTransform);
                m_transformStack.push(currentTransform);
            }
        }

        void Renderer::PopTransform() {
            if (m_initialized && !m_transformStack.empty()) {
                // ��ջ�лָ�֮ǰ�ı任
                D2D1_MATRIX_3X2_F previousTransform = m_transformStack.top();
                m_transformStack.pop();
                m_d2dContext->DC()->SetTransform(previousTransform);
            }
        }

        void Renderer::Translate(float x, float y) {
            if (m_initialized) {
                D2D1_MATRIX_3X2_F currentTransform;
                m_d2dContext->DC()->GetTransform(&currentTransform);

                // ����ƽ�ƾ����뵱ǰ�任���
                D2D1_MATRIX_3X2_F translation = D2D1::Matrix3x2F::Translation(x, y);
                m_d2dContext->DC()->SetTransform(translation * currentTransform);
            }
        }

        void Renderer::Rotate(float angle) {
            if (m_initialized) {
                D2D1_MATRIX_3X2_F currentTransform;
                m_d2dContext->DC()->GetTransform(&currentTransform);

                // ������ԭ��(0,0)��ת�ľ���
                // ��ת�����ɽڵ�ı任˳����ƣ�������������ָ��
                D2D1_MATRIX_3X2_F rotation = D2D1::Matrix3x2F::Rotation(
                    angle,
                    D2D1::Point2F(0.0f, 0.0f)
                );
                m_d2dContext->DC()->SetTransform(rotation * currentTransform);
            }
        }

        void Renderer::RotateRadians(float angle) {
            // ������ת��Ϊ�ǶȺ���� Rotate
            Rotate(angle * (180.0f / 3.14159265358979323846f));
        }

        void Renderer::Scale(float scaleX, float scaleY) {
            if (m_initialized) {
                D2D1_MATRIX_3X2_F currentTransform;
                m_d2dContext->DC()->GetTransform(&currentTransform);

                // ������ԭ��(0,0)���ŵľ���
                // ���������ɽڵ�ı任˳����ƣ�������������ָ��
                D2D1_MATRIX_3X2_F scale = D2D1::Matrix3x2F::Scale(
                    scaleX, scaleY,
                    D2D1::Point2F(0.0f, 0.0f)
                );
                m_d2dContext->DC()->SetTransform(scale * currentTransform);
            }
        }

        void Renderer::ResetTransform() {
            if (m_initialized) {
                // ����Ϊ��ȱ任����ձ任ջ
                m_d2dContext->DC()->SetTransform(D2D1::Matrix3x2F::Identity());
                while (!m_transformStack.empty()) {
                    m_transformStack.pop();
                }
            }
        }

        // ����� - ����ԭ����ȷ����任�ֿ�
        void Renderer::PushLayer(const D2D1_RECT_F& bounds) {
            if (m_initialized) {
                D2D1_LAYER_PARAMETERS layerParams = D2D1::LayerParameters(bounds);
                m_d2dContext->DC()->PushLayer(&layerParams, nullptr);
            }
        }

        void Renderer::PopLayer() {
            if (m_initialized) {
                m_d2dContext->DC()->PopLayer();
            }
        }

        void Renderer::PushClip(const D2D1_RECT_F& clipRect) {
            if (m_initialized) {
                m_d2dContext->DC()->PushAxisAlignedClip(clipRect, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
            }
        }

        void Renderer::PopClip() {
            if (m_initialized) {
                m_d2dContext->DC()->PopAxisAlignedClip();
            }
        }

        ID2D1SolidColorBrush* Renderer::CreateSolidColorBrush(const D2D1_COLOR_F& color) {
            if (!m_initialized) return nullptr;

            uint32_t colorHash = ColorToHash(color);
            auto it = m_brushCache.find(colorHash);
            if (it != m_brushCache.end()) {
                return it->second.Get();
            }

            // �����»���
            ComPtr<ID2D1SolidColorBrush> brush;
            HRESULT hr = m_d2dContext->DC()->CreateSolidColorBrush(color, brush.GetAddressOf());
            if (SUCCEEDED(hr)) {
                m_brushCache[colorHash] = brush;
                return brush.Get();
            }

            return nullptr;
        }

        ID2D1Bitmap* Renderer::CreateBitmapFromFile(const std::wstring& filePath) {
            if (!m_initialized) return nullptr;

            // ��ʼ�� WIC ����
            ComPtr<IWICImagingFactory> wicFactory;
            HRESULT hr = CoCreateInstance(
                CLSID_WICImagingFactory,
                nullptr,
                CLSCTX_INPROC_SERVER,
                IID_PPV_ARGS(wicFactory.GetAddressOf())
            );

            if (FAILED(hr)) return nullptr;

            // ���ļ�����������
            ComPtr<IWICBitmapDecoder> decoder;
            hr = wicFactory->CreateDecoderFromFilename(
                filePath.c_str(),
                nullptr,
                GENERIC_READ,
                WICDecodeMetadataCacheOnLoad,
                decoder.GetAddressOf()
            );

            if (FAILED(hr)) return nullptr;

            // ��ȡ��һ֡
            ComPtr<IWICBitmapFrameDecode> frame;
            hr = decoder->GetFrame(0, frame.GetAddressOf());
            if (FAILED(hr)) return nullptr;

            // ������ʽת����
            ComPtr<IWICFormatConverter> converter;
            hr = wicFactory->CreateFormatConverter(converter.GetAddressOf());
            if (FAILED(hr)) return nullptr;

            // ��ʼ����ʽת����
            hr = converter->Initialize(
                frame.Get(),
                GUID_WICPixelFormat32bppPBGRA, // D2D ���ݵ����ظ�ʽ
                WICBitmapDitherTypeNone,
                nullptr,
                0.0f,
                WICBitmapPaletteTypeMedianCut
            );

            if (FAILED(hr)) return nullptr;

            // ���� D2D λͼ
            ComPtr<ID2D1Bitmap> bitmap;
            hr = m_d2dContext->DC()->CreateBitmapFromWicBitmap(
                converter.Get(),
                nullptr,
                bitmap.GetAddressOf()
            );

            return SUCCEEDED(hr) ? bitmap.Detach() : nullptr;
        }

        // ʵ�ִ���Դ����λͼ
        ID2D1Bitmap* Renderer::CreateBitmapFromResource(int resourceId) {
            if (!m_initialized) return nullptr;

            // ��ȡ��ǰģ����
            HMODULE hModule = GetModuleHandle(nullptr);
            if (!hModule) return nullptr;

            // ������Դ
            HRSRC hResource = FindResource(hModule, MAKEINTRESOURCE(resourceId), L"PNG");
            if (!hResource) {
                // ��������������ʽ
                hResource = FindResource(hModule, MAKEINTRESOURCE(resourceId), L"BITMAP");
                if (!hResource) return nullptr;
            }

            // ������Դ
            HGLOBAL hGlobal = LoadResource(hModule, hResource);
            if (!hGlobal) return nullptr;

            // ������Դ
            LPVOID resourceData = LockResource(hGlobal);
            DWORD resourceSize = SizeofResource(hModule, hResource);
            if (!resourceData || resourceSize == 0) return nullptr;

            // ��ʼ�� WIC ����
            ComPtr<IWICImagingFactory> wicFactory;
            HRESULT hr = CoCreateInstance(
                CLSID_WICImagingFactory,
                nullptr,
                CLSCTX_INPROC_SERVER,
                IID_PPV_ARGS(wicFactory.GetAddressOf())
            );

            if (FAILED(hr)) return nullptr;

            // ������
            ComPtr<IWICStream> stream;
            hr = wicFactory->CreateStream(stream.GetAddressOf());
            if (FAILED(hr)) return nullptr;

            // ���ڴ��ʼ����
            hr = stream->InitializeFromMemory(
                reinterpret_cast<BYTE*>(resourceData),
                resourceSize
            );

            if (FAILED(hr)) return nullptr;

            // ����������
            ComPtr<IWICBitmapDecoder> decoder;
            hr = wicFactory->CreateDecoderFromStream(
                stream.Get(),
                nullptr,
                WICDecodeMetadataCacheOnLoad,
                decoder.GetAddressOf()
            );

            if (FAILED(hr)) return nullptr;

            // ��ȡ��һ֡
            ComPtr<IWICBitmapFrameDecode> frame;
            hr = decoder->GetFrame(0, frame.GetAddressOf());
            if (FAILED(hr)) return nullptr;

            // ������ʽת����
            ComPtr<IWICFormatConverter> converter;
            hr = wicFactory->CreateFormatConverter(converter.GetAddressOf());
            if (FAILED(hr)) return nullptr;

            // ��ʼ����ʽת����
            hr = converter->Initialize(
                frame.Get(),
                GUID_WICPixelFormat32bppPBGRA,
                WICBitmapDitherTypeNone,
                nullptr,
                0.0f,
                WICBitmapPaletteTypeMedianCut
            );

            if (FAILED(hr)) return nullptr;

            // ���� D2D λͼ
            ComPtr<ID2D1Bitmap> bitmap;
            hr = m_d2dContext->DC()->CreateBitmapFromWicBitmap(
                converter.Get(),
                nullptr,
                bitmap.GetAddressOf()
            );

            return SUCCEEDED(hr) ? bitmap.Detach() : nullptr;
        }

        ID2D1Bitmap* Renderer::CreateBitmapFromMemory(const void* data, UINT width, UINT height, UINT stride) {
            if (!m_initialized || !data) return nullptr;

            D2D1_BITMAP_PROPERTIES bitmapProps = D2D1::BitmapProperties(
                D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE)
            );

            ComPtr<ID2D1Bitmap> bitmap;
            HRESULT hr = m_d2dContext->DC()->CreateBitmap(
                D2D1::SizeU(width, height),
                data,
                stride,
                &bitmapProps,
                bitmap.GetAddressOf()
            );

            return SUCCEEDED(hr) ? bitmap.Detach() : nullptr;
        }

        IDWriteTextFormat* Renderer::CreateTextFormat(const std::wstring& fontFamily, float fontSize,
            DWRITE_FONT_WEIGHT fontWeight, DWRITE_FONT_STYLE fontStyle) {
            if (!m_initialized) return nullptr;

            std::wstring cacheKey = fontFamily + L"_" + std::to_wstring(fontSize) +
                L"_" + std::to_wstring(static_cast<int>(fontWeight)) +
                L"_" + std::to_wstring(static_cast<int>(fontStyle));

            auto it = m_textFormatCache.find(cacheKey);
            if (it != m_textFormatCache.end()) {
                return it->second.Get();
            }

            ComPtr<IDWriteTextFormat> textFormat;
            HRESULT hr = m_writeFactory->CreateTextFormat(
                fontFamily.c_str(),
                nullptr,
                fontWeight,
                fontStyle,
                DWRITE_FONT_STRETCH_NORMAL,
                fontSize,
                L"",
                textFormat.GetAddressOf()
            );

            if (SUCCEEDED(hr)) {
                m_textFormatCache[cacheKey] = textFormat;
                return textFormat.Detach();
            }

            return nullptr;
        }

        // �߼��ı���Ⱦʵ��
        void Renderer::DrawTextLayout(const std::wstring& text, float x, float y, float width, float height,
            const D2D1_COLOR_F& color, IDWriteTextFormat* textFormat) {
            if (!m_initialized || text.empty()) return;

            auto textLayout = CreateTextLayout(text, width, height, textFormat);
            if (textLayout) {
                DrawTextLayout(textLayout.Get(), x, y, color);
            }
        }

        void Renderer::DrawTextLayout(const std::wstring& text, float x, float y, float width, float height,
            const D2D1_COLOR_F& color, const std::wstring& fontFamily, float fontSize,
            DWRITE_FONT_WEIGHT fontWeight, DWRITE_FONT_STYLE fontStyle,
            DWRITE_TEXT_ALIGNMENT textAlignment, DWRITE_PARAGRAPH_ALIGNMENT paragraphAlignment,
            DWRITE_WORD_WRAPPING wordWrapping) {
            if (!m_initialized || text.empty()) return;

            auto textLayout = CreateTextLayout(text, width, height, fontFamily, fontSize,
                fontWeight, fontStyle, textAlignment, paragraphAlignment, wordWrapping);
            if (textLayout) {
                DrawTextLayout(textLayout.Get(), x, y, color);
            }
        }

        Microsoft::WRL::ComPtr<IDWriteTextLayout> Renderer::CreateTextLayout(const std::wstring& text,
            float maxWidth, float maxHeight, IDWriteTextFormat* textFormat) {
            if (!m_initialized || !m_writeFactory) return nullptr;

            Microsoft::WRL::ComPtr<IDWriteTextLayout> textLayout;
            HRESULT hr = m_writeFactory->CreateTextLayout(
                text.c_str(),
                static_cast<UINT32>(text.length()),
                textFormat,
                maxWidth,
                maxHeight,
                textLayout.GetAddressOf()
            );

            return SUCCEEDED(hr) ? textLayout : nullptr;
        }

        Microsoft::WRL::ComPtr<IDWriteTextLayout> Renderer::CreateTextLayout(const std::wstring& text,
            float maxWidth, float maxHeight, const std::wstring& fontFamily, float fontSize,
            DWRITE_FONT_WEIGHT fontWeight, DWRITE_FONT_STYLE fontStyle,
            DWRITE_TEXT_ALIGNMENT textAlignment, DWRITE_PARAGRAPH_ALIGNMENT paragraphAlignment,
            DWRITE_WORD_WRAPPING wordWrapping) {

            if (!m_initialized || !m_writeFactory) return nullptr;

            // �����ı���ʽ
            Microsoft::WRL::ComPtr<IDWriteTextFormat> textFormat;
            HRESULT hr = m_writeFactory->CreateTextFormat(
                fontFamily.c_str(),
                nullptr, // ���弯�ϣ�null��ʾϵͳĬ�ϣ�
                fontWeight,
                fontStyle,
                DWRITE_FONT_STRETCH_NORMAL,
                fontSize,
                L"", // locale
                textFormat.GetAddressOf()
            );

            if (FAILED(hr)) return nullptr;

            // �����ı���ʽ����
            SetTextFormatProperties(textFormat.Get(), textAlignment, paragraphAlignment, wordWrapping);

            // �����ı�����
            return CreateTextLayout(text, maxWidth, maxHeight, textFormat.Get());
        }

        void Renderer::DrawTextLayout(IDWriteTextLayout* textLayout, float x, float y, const D2D1_COLOR_F& color) {
            if (!m_initialized || !textLayout) return;

            ID2D1SolidColorBrush* brush = CreateSolidColorBrush(color);
            if (brush) {
                m_d2dContext->DC()->DrawTextLayout(
                    D2D1::Point2F(x, y),
                    textLayout,
                    brush
                );
            }
        }

        D2D1_SIZE_F Renderer::MeasureText(const std::wstring& text, float maxWidth, float maxHeight,
            IDWriteTextFormat* textFormat) {
            if (!m_initialized || text.empty()) return D2D1::SizeF(0, 0);

            auto textLayout = CreateTextLayout(text, maxWidth, maxHeight, textFormat);
            if (!textLayout) return D2D1::SizeF(0, 0);

            return MeasureTextLayout(textLayout.Get());
        }

        D2D1_SIZE_F Renderer::MeasureTextLayout(IDWriteTextLayout* textLayout) {
            if (!textLayout) return D2D1::SizeF(0, 0);

            DWRITE_TEXT_METRICS textMetrics;
            HRESULT hr = textLayout->GetMetrics(&textMetrics);

            if (SUCCEEDED(hr)) {
                return D2D1::SizeF(textMetrics.width, textMetrics.height);
            }

            return D2D1::SizeF(0, 0);
        }

        void Renderer::SetTextFormatProperties(IDWriteTextFormat* textFormat,
            DWRITE_TEXT_ALIGNMENT textAlignment,
            DWRITE_PARAGRAPH_ALIGNMENT paragraphAlignment,
            DWRITE_WORD_WRAPPING wordWrapping,
            DWRITE_READING_DIRECTION readingDirection,
            DWRITE_FLOW_DIRECTION flowDirection) {
            if (!textFormat) return;

            textFormat->SetTextAlignment(textAlignment);
            textFormat->SetParagraphAlignment(paragraphAlignment);
            textFormat->SetWordWrapping(wordWrapping);
            textFormat->SetReadingDirection(readingDirection);
            textFormat->SetFlowDirection(flowDirection);
        }

        bool Renderer::SetFontFallback(const std::wstring& primaryFont,
            const std::vector<std::wstring>& fallbackFonts) {
            // ���������Ҫ�����ӵ�ʵ�֣������ṩ�������
            // ʵ��ʵ����Ҫ�������������
            return true;
        }

        Microsoft::WRL::ComPtr<IDWriteFontCollection> Renderer::GetSystemFontCollection() {
            if (!m_initialized || !m_writeFactory) return nullptr;

            Microsoft::WRL::ComPtr<IDWriteFontCollection> fontCollection;
            HRESULT hr = m_writeFactory->GetSystemFontCollection(fontCollection.GetAddressOf());

            return SUCCEEDED(hr) ? fontCollection : nullptr;
        }

        bool Renderer::LoadBitmapFromFile(const std::wstring& filePath, const std::wstring& cacheKey) {
            if (!m_initialized) return false;

            std::wstring key = cacheKey.empty() ? filePath : cacheKey;

            // ����Ƿ��Ѽ���
            auto it = m_bitmapCache.find(key);
            if (it != m_bitmapCache.end()) {
                return true; // �Ѿ����ع���
            }

            // ���ļ�����λͼ
            ID2D1Bitmap* bitmap = CreateBitmapFromFile(filePath);
            if (bitmap) {
                m_bitmapCache[key] = bitmap;
                bitmap->Release(); // ComPtr ��������ü���
                return true;
            }

            return false;
        }

        bool Renderer::DrawCachedBitmap(const std::wstring& cacheKey, float x, float y, float opacity) {
            auto it = m_bitmapCache.find(cacheKey);
            if (it == m_bitmapCache.end()) return false;

            DrawBitmap(it->second.Get(), x, y, opacity);
            return true;
        }

        bool Renderer::DrawCachedBitmap(const std::wstring& cacheKey, float x, float y, float width, float height, float opacity) {
            auto it = m_bitmapCache.find(cacheKey);
            if (it == m_bitmapCache.end()) return false;

            DrawBitmap(it->second.Get(), x, y, width, height, opacity);
            return true;
        }

        void Renderer::UnloadBitmap(const std::wstring& cacheKey) {
            m_bitmapCache.erase(cacheKey);
        }

        void Renderer::ClearBitmapCache() {
            m_bitmapCache.clear();
        }

        ID2D1Bitmap* Renderer::GetCachedBitmap(const std::wstring& cacheKey) {
            auto it = m_bitmapCache.find(cacheKey);
            if (it != m_bitmapCache.end()) {
                return it->second.Get();
            }
            return nullptr;
        }

        void Renderer::Resize(UINT width, UINT height) {
            if (m_initialized && m_d2dContext) {
                m_width = width;
                m_height = height;
                m_d2dContext->Resize(width, height);
            }
        }

        void Renderer::Clear(const D2D1_COLOR_F& color) {
            if (m_initialized) {
                m_d2dContext->DC()->Clear(color);
            }
        }

        void Renderer::Flush() {
            if (m_initialized) {
                m_d2dContext->DC()->Flush();
            }
        }

        void Renderer::HandleResize(UINT width, UINT height) {
            Resize(width, height);
        }

        // ���ߺ���ʵ��
        D2D1_COLOR_F RGBToColorF(BYTE r, BYTE g, BYTE b, BYTE a) {
            return D2D1::ColorF(
                r / 255.0f,
                g / 255.0f,
                b / 255.0f,
                a / 255.0f
            );
        }



        D2D1_COLOR_F HSLToColorF(float h, float s, float l, float a) {
            // ��һ�� HSL ֵ
            h = fmodf(h, 360.0f);
            if (h < 0) h += 360.0f;
            s = std::max(0.0f, std::min(1.0f, s));
            l = std::max(0.0f, std::min(1.0f, l));

            float c = (1.0f - fabsf(2.0f * l - 1.0f)) * s;
            float x = c * (1.0f - fabsf(fmodf(h / 60.0f, 2.0f) - 1.0f));
            float m = l - c / 2.0f;

            float r, g, b;

            if (h >= 0 && h < 60) {
                r = c; g = x; b = 0;
            }
            else if (h >= 60 && h < 120) {
                r = x; g = c; b = 0;
            }
            else if (h >= 120 && h < 180) {
                r = 0; g = c; b = x;
            }
            else if (h >= 180 && h < 240) {
                r = 0; g = x; b = c;
            }
            else if (h >= 240 && h < 300) {
                r = x; g = 0; b = c;
            }
            else {
                r = c; g = 0; b = x;
            }

            return D2D1::ColorF(r + m, g + m, b + m, a);
        }



    } // namespace Graphics2D


} // namespace Otter