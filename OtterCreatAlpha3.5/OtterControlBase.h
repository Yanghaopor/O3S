// OtterControlBase.h
#pragma once
#include "Otter.h"
#include "Otter2D.h"
#include "OtterWebView2Renderer.h"
#include <functional>
#include <memory>
#include <variant>
#include <type_traits>
#include <iostream>
#include <wrl/client.h>

namespace OtterUI {

    // 泛型数据绑定类型
    template<typename T>
    class DataBinding {
    private:
        T m_value;
        std::function<void(const T&)> m_updateCallback;

    public:
        DataBinding(const T& initialValue = T{}) : m_value(initialValue) {}

        void SetValue(const T& value) {
            if (m_value != value) {
                m_value = value;
                if (m_updateCallback) {
                    m_updateCallback(value);
                }
            }
        }

        const T& GetValue() const { return m_value; }

        void SetUpdateCallback(std::function<void(const T&)> callback) {
            m_updateCallback = callback;
        }

        operator T() const { return m_value; }
    };

    // 自定义数据类型定义
    struct FormData {
        std::map<std::wstring, std::wstring> fields;
        std::wstring ToJson() const;
        static FormData FromJson(const std::wstring& json);
    };

    struct TableData {
        std::vector<std::vector<std::wstring>> rows;
        std::vector<std::wstring> headers;
        std::wstring ToJson() const;
        static TableData FromJson(const std::wstring& json);
    };

    struct VideoData {
        std::wstring url;
        bool autoplay = false;
        bool controls = true;
        bool loop = false;
        bool muted = false;
        std::wstring ToJson() const;
        static VideoData FromJson(const std::wstring& json);
    };

    // HTML构建器类
    class HtmlBuilder {
    private:
        std::wstring m_html;

    public:
        HtmlBuilder& operator+=(const std::wstring& content) {
            m_html += content;
            return *this;
        }

        HtmlBuilder& AddDoctype() {
            m_html += L"<!DOCTYPE html>\n";
            return *this;
        }

        HtmlBuilder& BeginHtml(const std::wstring& lang = L"en") {
            m_html += L"<html lang=\"" + lang + L"\">\n";
            return *this;
        }

        HtmlBuilder& EndHtml() {
            m_html += L"</html>\n";
            return *this;
        }

        HtmlBuilder& BeginHead() {
            m_html += L"<head>\n";
            return *this;
        }

        HtmlBuilder& EndHead() {
            m_html += L"</head>\n";
            return *this;
        }

        HtmlBuilder& BeginBody(const std::wstring& style = L"") {
            m_html += L"<body";
            if (!style.empty()) {
                m_html += L" style=\"" + style + L"\"";
            }
            m_html += L">\n";
            return *this;
        }

        HtmlBuilder& EndBody() {
            m_html += L"</body>\n";
            return *this;
        }

        HtmlBuilder& AddMeta(const std::wstring& charset = L"UTF-8") {
            m_html += L"<meta charset=\"" + charset + L"\">\n";
            return *this;
        }

        HtmlBuilder& AddTitle(const std::wstring& title) {
            m_html += L"<title>" + title + L"</title>\n";
            return *this;
        }

        HtmlBuilder& AddStyle(const std::wstring& css) {
            m_html += L"<style>\n" + css + L"\n</style>\n";
            return *this;
        }

        HtmlBuilder& AddScript(const std::wstring& javascript) {
            m_html += L"<script>\n" + javascript + L"\n</script>\n";
            return *this;
        }

        HtmlBuilder& AddDiv(const std::wstring& content = L"", const std::wstring& id = L"",
            const std::wstring& className = L"", const std::wstring& style = L"") {
            m_html += L"<div";
            if (!id.empty()) m_html += L" id=\"" + id + L"\"";
            if (!className.empty()) m_html += L" class=\"" + className + L"\"";
            if (!style.empty()) m_html += L" style=\"" + style + L"\"";
            m_html += L">" + content + L"</div>\n";
            return *this;
        }

        HtmlBuilder& AddInput(const std::wstring& type, const std::wstring& id = L"",
            const std::wstring& value = L"", const std::wstring& placeholder = L"") {
            m_html += L"<input type=\"" + type + L"\"";
            if (!id.empty()) m_html += L" id=\"" + id + L"\"";
            if (!value.empty()) m_html += L" value=\"" + value + L"\"";
            if (!placeholder.empty()) m_html += L" placeholder=\"" + placeholder + L"\"";
            m_html += L">\n";
            return *this;
        }

        HtmlBuilder& AddTextarea(const std::wstring& id = L"", const std::wstring& value = L"",
            const std::wstring& placeholder = L"", int rows = 3, int cols = 50) {
            m_html += L"<textarea";
            if (!id.empty()) m_html += L" id=\"" + id + L"\"";
            if (rows > 0) m_html += L" rows=\"" + std::to_wstring(rows) + L"\"";
            if (cols > 0) m_html += L" cols=\"" + std::to_wstring(cols) + L"\"";
            if (!placeholder.empty()) m_html += L" placeholder=\"" + placeholder + L"\"";
            m_html += L">" + value + L"</textarea>\n";
            return *this;
        }

        HtmlBuilder& AddButton(const std::wstring& text, const std::wstring& id = L"",
            const std::wstring& onClick = L"") {
            m_html += L"<button";
            if (!id.empty()) m_html += L" id=\"" + id + L"\"";
            if (!onClick.empty()) m_html += L" onclick=\"" + onClick + L"\"";
            m_html += L">" + text + L"</button>\n";
            return *this;
        }

        const std::wstring& GetHtml() const { return m_html; }
        void Clear() { m_html.clear(); }
    };

    // CSS构建器类
    class CssBuilder {
    private:
        std::wstring m_css;

    public:
        CssBuilder& operator+=(const std::wstring& content) {
            m_css += content;
            return *this;
        }

        CssBuilder& AddRule(const std::wstring& selector, const std::wstring& properties) {
            m_css += selector + L" { " + properties + L" }\n";
            return *this;
        }

        CssBuilder& AddClass(const std::wstring& className, const std::wstring& properties) {
            return AddRule(L"." + className, properties);
        }

        CssBuilder& AddId(const std::wstring& id, const std::wstring& properties) {
            return AddRule(L"#" + id, properties);
        }

        CssBuilder& AddElement(const std::wstring& element, const std::wstring& properties) {
            return AddRule(element, properties);
        }

        const std::wstring& GetCss() const { return m_css; }
        void Clear() { m_css.clear(); }
    };

    // JavaScript构建器类
    class JsBuilder {
    private:
        std::wstring m_js;

    public:
        JsBuilder& operator+=(const std::wstring& content) {
            m_js += content;
            return *this;
        }

        JsBuilder& AddFunction(const std::wstring& name, const std::wstring& parameters,
            const std::wstring& body) {
            m_js += L"function " + name + L"(" + parameters + L") {\n" + body + L"\n}\n";
            return *this;
        }

        JsBuilder& AddEventListener(const std::wstring& elementId, const std::wstring& event,
            const std::wstring& handler) {
            m_js += L"document.getElementById('" + elementId + L"').addEventListener('" +
                event + L"', " + handler + L");\n";
            return *this;
        }

        JsBuilder& AddVariable(const std::wstring& name, const std::wstring& value,
            bool useConst = true) {
            m_js += (useConst ? L"const " : L"let ") + name + L" = " + value + L";\n";
            return *this;
        }

        JsBuilder& AddPostMessage(const std::wstring& data) {
            m_js += L"if (window.chrome && window.chrome.webview) {\n";
            m_js += L"  window.chrome.webview.postMessage(" + data + L");\n";
            m_js += L"}\n";
            return *this;
        }

        const std::wstring& GetJs() const { return m_js; }
        void Clear() { m_js.clear(); }
    };

    // 子窗口配置
    struct ChildWindowConfig {
        bool show = true;
        bool resizable = false;
        bool draggable = false;
        bool stretchable = false;
        bool noTitleBar = false;
        DWORD style = WS_CHILD | WS_VISIBLE;
        DWORD exStyle = 0;
        std::wstring className = L"OtterWebViewControl";
        std::wstring title = L"WebView Control";
        int childId = 1000; // 子窗口ID
    };

    // WebView控件基类
    template<typename T = std::wstring>
    class WebViewControlBase {
    protected:
        Otter::OtterWindow* m_parentWindow;  // 使用 OtterWindow 作为父窗口
        HWND m_childHwnd;                    // 子窗口句柄
        std::unique_ptr<OtterWeb::OtterWebView2Renderer> m_webViewRenderer;
        Otter::Graphics2D::Renderer* m_renderer;

        // 配置
        RECT m_rect;
        ChildWindowConfig m_windowConfig;

        // 构建器
        HtmlBuilder m_htmlBuilder;
        CssBuilder m_cssBuilder;
        JsBuilder m_jsBuilder;

        // 数据绑定
        DataBinding<T> m_data;
        std::function<void(const T&)> m_dataChangedCallback;

        // 鼠标拖动支持
        bool m_isDragging = false;
        POINT m_dragStartPos;
        POINT m_windowStartPos;

    protected:
        // 生成完整HTML
        virtual std::wstring GenerateCompleteHtml() {
            HtmlBuilder builder;
            builder.AddDoctype()
                .BeginHtml()
                .BeginHead()
                .AddMeta()
                .AddTitle(L"WebView Control")
                .AddStyle(m_cssBuilder.GetCss())
                .EndHead()
                .BeginBody(L"margin: 0; padding: 0; background: transparent;")
                .AddDiv(L"", L"content", L"", L"width: 100%; height: 100%;")
                .AddScript(m_jsBuilder.GetJs())
                .EndBody()
                .EndHtml();
            return builder.GetHtml();
        }

        // 子窗口消息处理
        virtual LRESULT HandleChildWindowMessage(UINT msg, WPARAM wParam, LPARAM lParam) {
            switch (msg) {
            case WM_LBUTTONDOWN:
                if (m_windowConfig.draggable) {
                    StartDragging();
                }
                break;

            case WM_LBUTTONUP:
                if (m_isDragging) {
                    StopDragging();
                }
                break;

            case WM_MOUSEMOVE:
                if (m_isDragging) {
                    HandleDragging();
                }
                break;

            case WM_SIZE:
                if (m_webViewRenderer) {
                    RECT clientRect;
                    GetClientRect(m_childHwnd, &clientRect);
                    m_webViewRenderer->SetRect(clientRect);
                }
                break;

            case WM_PAINT:
                // 如果需要自定义绘制，可以在这里处理
                break;

            case WM_ERASEBKGND:
                // 阻止背景擦除，避免闪烁
                return 1;
            }
            return DefWindowProc(m_childHwnd, msg, wParam, lParam);
        }

        // 开始拖动
        virtual void StartDragging() {
            m_isDragging = true;
            GetCursorPos(&m_dragStartPos);

            RECT windowRect;
            GetWindowRect(m_childHwnd, &windowRect);
            m_windowStartPos.x = windowRect.left;
            m_windowStartPos.y = windowRect.top;

            SetCapture(m_childHwnd);
        }

        // 处理拖动
        virtual void HandleDragging() {
            if (!m_isDragging) return;

            POINT currentPos;
            GetCursorPos(&currentPos);

            int deltaX = currentPos.x - m_dragStartPos.x;
            int deltaY = currentPos.y - m_dragStartPos.y;

            SetWindowPos(m_childHwnd, nullptr,
                m_windowStartPos.x + deltaX,
                m_windowStartPos.y + deltaY,
                0, 0, SWP_NOSIZE | SWP_NOZORDER);
        }

        // 停止拖动
        virtual void StopDragging() {
            m_isDragging = false;
            ReleaseCapture();
        }

        // 初始化WebView消息处理
        virtual void InitializeWebViewHandlers() {
            if (!m_webViewRenderer || !m_webViewRenderer->IsInitialized()) return;

            auto webView = m_webViewRenderer->GetWebView();
            if (webView) {
                webView->add_WebMessageReceived(
                    Microsoft::WRL::Callback<ICoreWebView2WebMessageReceivedEventHandler>(
                        [this](ICoreWebView2* sender, ICoreWebView2WebMessageReceivedEventArgs* args) -> HRESULT {
                            LPWSTR json = nullptr;
                            if (SUCCEEDED(args->get_WebMessageAsJson(&json)) && json) {
                                HandleWebMessage(json);
                                CoTaskMemFree(json);
                            } else {
                                LPWSTR str = nullptr;
                                if (SUCCEEDED(args->TryGetWebMessageAsString(&str)) && str) {
                                    HandleWebMessage(str);
                                    CoTaskMemFree(str);
                                }
                            }
                            return S_OK;
                        }).Get(), nullptr);
            }
        }

        // 处理Web消息 - 需要子类实现
        virtual void HandleWebMessage(const std::wstring& message) = 0;

        // 发送数据到WebView
        virtual void SendDataToWebView(const T& data) = 0;

    public:
        // 修改构造函数，使用 OtterWindow 作为父窗口
        WebViewControlBase(Otter::OtterWindow* parentWindow, const RECT& rect,
            Otter::Graphics2D::Renderer* renderer = nullptr)
            : m_parentWindow(parentWindow)
            , m_rect(rect)
            , m_renderer(renderer) {

            // 从父窗口获取渲染器（如果未提供）
            if (!m_renderer && m_parentWindow) {
                // 这里需要根据实际实现来获取渲染器
                // 可能需要扩展 OtterWindow 类来提供渲染器访问
            }

            CreateChildWindow();
        }

        virtual ~WebViewControlBase() {
            if (m_childHwnd && IsWindow(m_childHwnd)) {
                DestroyWindow(m_childHwnd);
            }
        }

        // 使用 OtterWindow 的 CreateChildWindow 方法创建子窗口
        bool CreateChildWindow() {
            std::wcout << L"开始通过 OtterWindow 创建子窗口..." << std::endl;

            // 检查父窗口是否有效
            if (!m_parentWindow || !m_parentWindow->IsWindowValid()) {
                std::wcout << L"父窗口无效!" << std::endl;
                return false;
            }
            std::wcout << L"父窗口有效: " << m_parentWindow->GetHwnd() << std::endl;

            // 使用 OtterWindow 创建子窗口
            m_childHwnd = m_parentWindow->CreateChildWindow(
                m_windowConfig.childId,
                m_windowConfig.className,
                m_windowConfig.title,
                m_rect.left, m_rect.top,
                m_rect.right - m_rect.left,
                m_rect.bottom - m_rect.top,
                m_windowConfig.style,
                m_windowConfig.exStyle
            );

            if (!m_childHwnd) {
                std::wcout << L"通过 OtterWindow 创建子窗口失败!" << std::endl;
                return false;
            }
            std::wcout << L"子窗口创建成功: " << m_childHwnd << std::endl;

            // 设置子窗口回调
            m_parentWindow->SetChildWindowCallback(m_windowConfig.childId,
                [this](HWND childHwnd, UINT msg, WPARAM wParam, LPARAM lParam) -> bool {
                    return HandleChildWindowCallback(childHwnd, msg, wParam, lParam);
                });

            // 创建WebView2渲染器
            RECT clientRect;
            GetClientRect(m_childHwnd, &clientRect);
            std::wcout << L"开始创建WebView2渲染器..." << std::endl;

            try {
                m_webViewRenderer = std::make_unique<OtterWeb::OtterWebView2Renderer>(
                    m_childHwnd, clientRect, m_renderer);

                if (!m_webViewRenderer) {
                    std::wcout << L"创建WebView2渲染器失败!" << std::endl;
                    return false;
                }
                std::wcout << L"WebView2渲染器创建成功" << std::endl;

                // 设置透明背景
                m_webViewRenderer->SetTransparentBackground(true);

                // 设置初始化回调
                m_webViewRenderer->SetInitializedCallback([this]() {
                    std::wcout << L"WebView2初始化完成回调被调用!" << std::endl;
                    InitializeWebView();
                    });

                // 立即尝试初始化
                std::wcout << L"开始初始化WebView2..." << std::endl;
                if (m_webViewRenderer->Initialize()) {
                    std::wcout << L"WebView2初始化请求已发送" << std::endl;
                }
                else {
                    std::wcout << L"WebView2初始化请求失败" << std::endl;
                }
            }
            catch (const std::exception& e) {
                std::wcout << L"创建WebView2渲染器时发生异常: " << e.what() << std::endl;
                return false;
            }

            return true;
        }

        // 处理子窗口回调（供 OtterWindow 调用）
        bool HandleChildWindowCallback(HWND childHwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
            // 只处理我们关心的消息
            switch (msg) {
            case WM_SIZE:
            case WM_PAINT:
            case WM_ERASEBKGND:
            case WM_LBUTTONDOWN:
            case WM_LBUTTONUP:
            case WM_MOUSEMOVE:
                HandleChildWindowMessage(msg, wParam, lParam);
                return true; // 表示已处理
            }
            return false; // 表示未处理，继续默认处理
        }

        // 初始化WebView
        virtual void InitializeWebView() {
            if (!m_webViewRenderer) return;

            // 加载HTML
            m_webViewRenderer->LoadHtml(GenerateCompleteHtml());

            // 初始化消息处理
            InitializeWebViewHandlers();
        }

        // HTML构建器访问
        HtmlBuilder& GetHtmlBuilder() { return m_htmlBuilder; }
        CssBuilder& GetCssBuilder() { return m_cssBuilder; }
        JsBuilder& GetJsBuilder() { return m_jsBuilder; }

        // 设置自定义HTML（完全覆盖）
        void SetCustomHtml(const std::wstring& html) {
            m_htmlBuilder.Clear();
            m_htmlBuilder += html;

            if (m_webViewRenderer && m_webViewRenderer->IsInitialized()) {
                m_webViewRenderer->LoadHtml(html);
            }
        }

        // 数据绑定操作
        void SetData(const T& data) {
            m_data.SetValue(data);
            SendDataToWebView(data);
        }

        const T& GetData() const {
            return m_data.GetValue();
        }

        void SetDataChangedCallback(std::function<void(const T&)> callback) {
            m_dataChangedCallback = callback;
        }

        // 窗口配置
        void SetWindowConfig(const ChildWindowConfig& config) {
            m_windowConfig = config;
            UpdateWindowStyle();
        }

        ChildWindowConfig GetWindowConfig() const {
            return m_windowConfig;
        }

        // 更新窗口样式
        void UpdateWindowStyle() {
            if (m_childHwnd && IsWindow(m_childHwnd)) {
                SetWindowLong(m_childHwnd, GWL_STYLE, m_windowConfig.style);
                SetWindowLong(m_childHwnd, GWL_EXSTYLE, m_windowConfig.exStyle);

                SetWindowPos(m_childHwnd, nullptr, 0, 0, 0, 0,
                    SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
            }
        }

        // 位置和大小
        virtual void SetRect(const RECT& rect) {
            m_rect = rect;
            if (m_childHwnd && IsWindow(m_childHwnd)) {
                SetWindowPos(m_childHwnd, nullptr,
                    rect.left, rect.top,
                    rect.right - rect.left,
                    rect.bottom - rect.top,
                    SWP_NOZORDER);
            }
        }

        RECT GetRect() const {
            return m_rect;
        }

        // 显示/隐藏
        void SetVisible(bool visible) {
            m_windowConfig.show = visible;
            if (m_childHwnd && IsWindow(m_childHwnd)) {
                ShowWindow(m_childHwnd, visible ? SW_SHOW : SW_HIDE);
            }
            if (m_webViewRenderer) {
                m_webViewRenderer->SetVisible(visible);
            }
        }

        bool IsVisible() const {
            return m_windowConfig.show;
        }

        // 重新加载HTML
        void ReloadHtml() {
            if (m_webViewRenderer && m_webViewRenderer->IsInitialized()) {
                m_webViewRenderer->LoadHtml(GenerateCompleteHtml());
            }
        }

        // 执行JavaScript
        void ExecuteScript(const std::wstring& script) {
            if (m_webViewRenderer && m_webViewRenderer->IsInitialized()) {
                m_webViewRenderer->ExecuteScript(script);
            }
        }

        // 获取窗口句柄
        HWND GetWindowHandle() const {
            return m_childHwnd;
        }

        // 获取父 OtterWindow
        Otter::OtterWindow* GetParentWindow() const {
            return m_parentWindow;
        }

        // 检查是否初始化完成
        bool IsInitialized() const {
            return m_webViewRenderer && m_webViewRenderer->IsInitialized();
        }

        // 渲染方法 - 与 OtterWindow 渲染循环集成
        virtual void Render() {
            if (m_webViewRenderer && m_renderer) {
                m_webViewRenderer->Render(*m_renderer);
            }
        }

        // 处理窗口消息 - 供父窗口调用
        virtual bool HandleWindowMessage(UINT message, WPARAM wParam, LPARAM lParam) {
            if (m_webViewRenderer) {
                return m_webViewRenderer->HandleWindowMessage(message, wParam, lParam);
            }
            return false;
        }
    };

    // 便捷类型定义
    using TextWebViewControl = WebViewControlBase<std::wstring>;
    using IntWebViewControl = WebViewControlBase<int>;
    using BoolWebViewControl = WebViewControlBase<bool>;
    using FormWebViewControl = WebViewControlBase<FormData>;
    using TableWebViewControl = WebViewControlBase<TableData>;
    using VideoWebViewControl = WebViewControlBase<VideoData>;

} // namespace OtterUI
