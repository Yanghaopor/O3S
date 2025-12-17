#pragma once
#include "Otter.h"
#include <chrono>
#include <stdexcept>
#include <fstream>
#include <dwmapi.h>
#include <shellscalingapi.h>
#include <mutex>
#include <condition_variable>
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "shcore.lib") // DPI
#include <windowsx.h>  //  GET_X_LPARAM 


namespace Otter {

    // HWNDOtterWindow
    static std::map<HWND, OtterWindow*> g_windowMap;
    static std::map<HWND, OtterWindow*> g_childWindowMap;
    static std::recursive_mutex g_windowMapMutex; // 
    static int s_windowCounter = 0; // 

    // 
    class AutoReleaseDC {
    private:
        HDC m_hdc;
        HWND m_hwnd;
    public:
        AutoReleaseDC(HDC hdc, HWND hwnd) : m_hdc(hdc), m_hwnd(hwnd) {}
        ~AutoReleaseDC() {
            if (m_hdc && m_hwnd) {
                ReleaseDC(m_hwnd, m_hdc);
            }
        }
    };

    //  SetupLayeredWindow  DWM 
    void SetupLayeredWindow(HWND hwnd)
    {
        // 
        SetWindowLong(hwnd, GWL_EXSTYLE,
            GetWindowLong(hwnd, GWL_EXSTYLE) | WS_EX_LAYERED | WS_EX_COMPOSITED);

        // DWM
        BOOL compositionEnabled = TRUE;
        DwmIsCompositionEnabled(&compositionEnabled);

        if (compositionEnabled)
        {
            // DWM
            DWM_BLURBEHIND bb = { 0 };
            bb.dwFlags = DWM_BB_ENABLE | DWM_BB_BLURREGION;
            bb.fEnable = TRUE;
            bb.hRgnBlur = NULL;
            DwmEnableBlurBehindWindow(hwnd, &bb);

            // API
            COLORREF colorizationColor;
            BOOL opaque;
            DwmGetColorizationColor(&colorizationColor, &opaque);
            // DWMWA_COLORIZATION_COLOR 
        }

        //  - Alpha
        SetLayeredWindowAttributes(hwnd, 0, 255, LWA_ALPHA);
    }

    class AutoDeleteObject {
    private:
        HGDIOBJ m_object;
    public:
        AutoDeleteObject(HGDIOBJ object) : m_object(object) {}
        ~AutoDeleteObject() {
            if (m_object) {
                DeleteObject(m_object);
            }
        }
    };

    class AutoDeleteRegion {
    private:
        HRGN m_region;
    public:
        AutoDeleteRegion(HRGN region) : m_region(region) {}
        ~AutoDeleteRegion() {
            if (m_region) {
                DeleteObject(m_region);
            }
        }
        // 
        HRGN Get() const { return m_region; }
        // 
        HRGN Release() {
            HRGN region = m_region;
            m_region = nullptr;
            return region;
        }
    };

    // DPI
    static float GetDPIScalingFactor(HWND hwnd = nullptr) {
        static float scalingFactor = 1.0f;
        static bool initialized = false;

        if (!initialized) {
            HDC hdc = GetDC(nullptr);
            if (hdc) {
                scalingFactor = GetDeviceCaps(hdc, LOGPIXELSX) / 96.0f;
                ReleaseDC(nullptr, hdc);
            }
            initialized = true;
        }

        // DPI
        if (hwnd) {
            UINT dpi = GetDpiForWindow(hwnd);
            if (dpi != 0) {
                return dpi / 96.0f;
            }
        }

        return scalingFactor;
    }

    // DPI
    static int ScaleForDPI(int value, HWND hwnd = nullptr) {
        return static_cast<int>(value * GetDPIScalingFactor(hwnd));
    }

    static RECT ScaleForDPI(const RECT& rect, HWND hwnd = nullptr) {
        float scale = GetDPIScalingFactor(hwnd);
        return {
            static_cast<LONG>(rect.left * scale),
            static_cast<LONG>(rect.top * scale),
            static_cast<LONG>(rect.right * scale),
            static_cast<LONG>(rect.bottom * scale)
        };
    }

    // 
    class WindowCreateGuard {
    private:
        OtterWindow* m_window;
        bool m_committed;
    public:
        WindowCreateGuard(OtterWindow* window) : m_window(window), m_committed(false) {}

        void Commit() { m_committed = true; }

        ~WindowCreateGuard() {
            if (!m_committed && m_window && m_window->GetHwnd()) {
                // 
                DestroyWindow(m_window->GetHwnd());
            }
        }
    };

    // 
    OtterWindow::OtterWindow(int wide, int tall, const std::wstring& title,
        const std::wstring& className, int style)
        : m_hwnd(nullptr), m_hInstance(GetModuleHandle(nullptr)), m_title(title), m_style(style),
        m_isLayered(false), m_hasCustomShape(false), m_clickCount(0), m_lastClickButton(-1),
        m_minWidth(10), m_minHeight(10) {

        // DPI
        SetProcessDpiAwareness(PROCESS_PER_MONITOR_DPI_AWARE);

        // DPI
        m_wide = ScaleForDPI(wide);
        m_tall = ScaleForDPI(tall);

        // 硿� IME 在窗口创建时袐��?
        // 默�情况下，Windows 会为带有 CS_IME 样式的窗口启�?IME
        // 如果需要显式控制，叻�在这里添�?ImmAssociateContext(m_hwnd, NULL) �?ImmAssociateContext(m_hwnd, hIMC)
        // 但由�?m_hwnd 此时尚未创建，因此不适合在这里操作�?
        // 保持默�行为，依�?CS_IME 样式�?

        // 
        if (className.empty()) {
            // 
            s_windowCounter++;
            m_className = L"OtterWindowClass_" + std::to_wstring(s_windowCounter);
        }
        else {
            m_className = className;
        }

        // 
        m_icons.smallIcon = nullptr;
        m_icons.largeIcon = nullptr;
        m_icons.appIcon = nullptr;

        // 
        m_layeredAttribs.opacity = 255;
        m_layeredAttribs.colorKey = 0;
        m_layeredAttribs.flags = LWA_ALPHA;

        // 
        m_shape.type = SHAPE_RECTANGLE;
        m_shape.cornerRadius = 0;
        m_shape.customRegion = nullptr;

        // 
        m_lastClickTime = std::chrono::steady_clock::now();
        m_lastClickPos = { 0, 0 };

        // 
        m_flagCheckEnabled = false;
        m_flagPointer = nullptr;
        m_checkInterval = 100; // 100
        m_flagCheckRunning = false;

        m_imeEnabled = true;
        m_textInputCallback = nullptr;
        m_imeCompositionCallback = nullptr;
    }

    //  - 
    OtterWindow::~OtterWindow() {
        try {
            // 
            DisableFlagCheck();
            // 
            if (m_flagCheckThread.joinable()) {
                m_flagCheckThread.join();
            }

            // 
            for (auto& child : m_childWindows) {
                if (child.second.hwnd && IsWindow(child.second.hwnd)) {
                    DestroyWindow(child.second.hwnd);
                }
            }
            m_childWindows.clear();

            // 
            if (m_shape.customRegion) {
                DeleteObject(m_shape.customRegion);
                m_shape.customRegion = nullptr;
            }

            // 
            if (m_icons.smallIcon) {
                DestroyIcon(m_icons.smallIcon);
                m_icons.smallIcon = nullptr;
            }
            if (m_icons.largeIcon) {
                DestroyIcon(m_icons.largeIcon);
                m_icons.largeIcon = nullptr;
            }
            if (m_icons.appIcon) {
                DestroyIcon(m_icons.appIcon);
                m_icons.appIcon = nullptr;
            }

            // 
            if (m_hwnd) {
                std::lock_guard<std::recursive_mutex> lock(g_windowMapMutex);
                g_windowMap.erase(m_hwnd);

                if (IsWindow(m_hwnd)) {
                    DestroyWindow(m_hwnd);
                }
                m_hwnd = nullptr;
            }
        }
        catch (const std::exception& e) {
            // 
            OutputDebugStringA(("OtterWindow destructor error: " + std::string(e.what())).c_str());
        }
        catch (...) {
            OutputDebugStringA("OtterWindow destructor unknown error");
        }
    }

    //  - 
    bool OtterWindow::Create() {
        try {
            WindowCreateGuard guard(this);

            // 
            WNDCLASSEX wc = {};
            wc.cbSize = sizeof(WNDCLASSEX);
            wc.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS | CS_IME;  // 添加 CS_IME
            wc.lpfnWndProc = StaticWndProc;
            wc.hInstance = m_hInstance;
            wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
            wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
            wc.lpszClassName = m_className.c_str();
            wc.hIconSm = m_icons.smallIcon;
            wc.hIcon = m_icons.largeIcon;

            if (!RegisterClassEx(&wc)) {
                throw std::runtime_error("Failed to register window class");
            }

            // 
            DWORD dwStyle = WS_OVERLAPPEDWINDOW;
            DWORD dwExStyle = 0;

            if (m_style & BORDERLESS) {
                dwStyle = WS_POPUP;
            }
            if (m_style & RESIZABLE) {
                dwStyle |= WS_THICKFRAME;
            }
            if (m_style & ALWAYS_ON_TOP) {
                dwExStyle |= WS_EX_TOPMOST;
            }
            if (m_style & LAYERED) {
                dwExStyle |= WS_EX_LAYERED;
                m_isLayered = true;
            }
            if (m_style & NO_TASKBAR) {
                dwExStyle |= WS_EX_TOOLWINDOW;
            }
            if (m_style & TOOL_WINDOW) {
                dwExStyle |= WS_EX_TOOLWINDOW;
            }

            // DPI
            RECT rect = { 0, 0, m_wide, m_tall };
            AdjustWindowRectEx(&rect, dwStyle, FALSE, dwExStyle);

            // 
            m_hwnd = CreateWindowEx(
                dwExStyle,
                m_className.c_str(),
                m_title.c_str(),
                dwStyle,
                CW_USEDEFAULT, CW_USEDEFAULT,
                rect.right - rect.left,
                rect.bottom - rect.top,
                nullptr,
                nullptr,
                m_hInstance,
                this
            );

            if (!m_hwnd) {
                throw std::runtime_error("Failed to create window");

            }

            if (m_hwnd) {
                // 硿�窗口叻�接收IME输入
                HIMC himc = ImmGetContext(m_hwnd);
                if (himc) {
                    // 设置IME为打开状�?
                    ImmSetOpenStatus(himc, TRUE);
                    // 设置输入模式（中文）
                    ImmSetConversionStatus(himc, IME_CMODE_NATIVE, 0);
                    ImmReleaseContext(m_hwnd, himc);
                }
            }

            // 
            if (m_isLayered) {
                SetLayeredWindowAttributes(m_hwnd, m_layeredAttribs.colorKey,
                    m_layeredAttribs.opacity, m_layeredAttribs.flags);
            }

            // 
            UpdateWindowShape();

            // 
            {
                std::lock_guard<std::recursive_mutex> lock(g_windowMapMutex);
                g_windowMap[m_hwnd] = this;
            }

            guard.Commit();
            return true;
        }
        catch (const std::exception& e) {
            OutputDebugStringA(("OtterWindow::Create error: " + std::string(e.what())).c_str());
            return false;
        }
        catch (...) {
            OutputDebugStringA("OtterWindow::Create unknown error");
            return false;
        }
    }

    // 
    void OtterWindow::Show(int delayMilliseconds) {
        if (m_hwnd && IsWindow(m_hwnd)) {
            // 如果设置了延迟，则在显示窗口前等待
            if (delayMilliseconds > 0) {
                // 使用 std::this_thread::sleep_for 进行精确等待
                std::this_thread::sleep_for(std::chrono::milliseconds(delayMilliseconds));
            }

            // 显示窗口
            ShowWindow(m_hwnd, SW_SHOW);
            // 更新窗口，确保绘制消息被发送
            UpdateWindow(m_hwnd);
        }
    }

    // 
    void OtterWindow::Hide() {
        if (m_hwnd && IsWindow(m_hwnd)) {
            ShowWindow(m_hwnd, SW_HIDE);
        }
    }

    // 
    void OtterWindow::Close() {
        if (m_hwnd && IsWindow(m_hwnd)) {
            PostMessage(m_hwnd, WM_CLOSE, 0, 0);
        }
    }

    // 
    void OtterWindow::Minimize() {
        if (m_hwnd && IsWindow(m_hwnd)) {
            ShowWindow(m_hwnd, SW_MINIMIZE);
        }
    }

    // 
    void OtterWindow::Maximize() {
        if (m_hwnd && IsWindow(m_hwnd)) {
            ShowWindow(m_hwnd, SW_MAXIMIZE);
        }
    }

    // 
    void OtterWindow::Restore() {
        if (m_hwnd && IsWindow(m_hwnd)) {
            ShowWindow(m_hwnd, SW_RESTORE);
        }
    }

    // 
    void OtterWindow::SetTitle(const std::wstring& title) {
        m_title = title;
        if (m_hwnd && IsWindow(m_hwnd)) {
            SetWindowText(m_hwnd, m_title.c_str());
        }
    }

    // 
    void OtterWindow::SetStyle(int style) {
        m_style = style;
        // 
    }

    // DPI
    void OtterWindow::SetSize(int wide, int tall) {
        m_wide = ScaleForDPI(wide, m_hwnd);
        m_tall = ScaleForDPI(tall, m_hwnd);
        if (m_hwnd && IsWindow(m_hwnd)) {
            SetWindowPos(m_hwnd, nullptr, 0, 0, m_wide, m_tall, SWP_NOMOVE | SWP_NOZORDER);
        }
    }

    // 
    void OtterWindow::SetPosition(int x, int y) {
        if (m_hwnd && IsWindow(m_hwnd)) {
            SetWindowPos(m_hwnd, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
        }
    }

    // 
    void OtterWindow::SetOpacity(BYTE opacity) {
        m_layeredAttribs.opacity = opacity;
        if (m_hwnd && m_isLayered && IsWindow(m_hwnd)) {
            SetLayeredWindowAttributes(m_hwnd, m_layeredAttribs.colorKey,
                opacity, m_layeredAttribs.flags);
        }
    }

    // 
    void OtterWindow::SetAlwaysOnTop(bool onTop) {
        if (m_hwnd && IsWindow(m_hwnd)) {
            SetWindowPos(m_hwnd, onTop ? HWND_TOPMOST : HWND_NOTOPMOST,
                0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
        }
    }

    //  - 
    bool OtterWindow::SetIcon(HICON icon, bool smalle) {
        try {
            if (smalle) {
                if (m_icons.smallIcon) DestroyIcon(m_icons.smallIcon);
                m_icons.smallIcon = icon;
            }
            else {
                if (m_icons.largeIcon) DestroyIcon(m_icons.largeIcon);
                m_icons.largeIcon = icon;
            }

            if (m_hwnd && IsWindow(m_hwnd)) {
                SendMessage(m_hwnd, WM_SETICON, smalle ? ICON_SMALL : ICON_BIG, (LPARAM)icon);
            }
            return true;
        }
        catch (...) {
            return false;
        }
    }

    //  - 
    bool OtterWindow::SetIconFromFile(const std::wstring& filePath, int width, int height) {
        try {
            if (width == 0 || height == 0) {
                HICON icon = (HICON)LoadImage(nullptr, filePath.c_str(), IMAGE_ICON,
                    GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON),
                    LR_LOADFROMFILE);
                if (icon) {
                    return SetIcon(icon, false);
                }
            }
            else {
                HICON icon = (HICON)LoadImage(nullptr, filePath.c_str(), IMAGE_ICON,
                    width, height, LR_LOADFROMFILE);
                if (icon) {
                    return SetIcon(icon, (width <= 16));
                }
            }
            return false;
        }
        catch (...) {
            return false;
        }
    }

    //  - 
    bool OtterWindow::SetIconFromResource(int resourceId, bool smalle) {
        try {
            HICON icon = LoadIcon(m_hInstance, MAKEINTRESOURCE(resourceId));
            if (icon) {
                return SetIcon(icon, smalle);
            }
            return false;
        }
        catch (...) {
            return false;
        }
    }

    // 
    void OtterWindow::SetWindowShape(WindowShape shape, int cornerRadius) {
        m_shape.type = shape;
        m_shape.cornerRadius = cornerRadius;
        m_hasCustomShape = (shape != SHAPE_RECTANGLE);

        UpdateWindowShape();
    }

    //  - 
    bool OtterWindow::SetCustomShape(const std::vector<POINT>& points) {
        try {
            if (points.size() < 3) return false;

            m_shape.type = SHAPE_CUSTOM;
            m_shape.points = points;
            m_hasCustomShape = true;

            UpdateWindowShape();
            return true;
        }
        catch (...) {
            return false;
        }
    }

    // 
    void OtterWindow::ResetShape() {
        m_shape.type = SHAPE_RECTANGLE;
        m_shape.cornerRadius = 0;
        m_shape.points.clear();
        m_hasCustomShape = false;

        if (m_shape.customRegion) {
            DeleteObject(m_shape.customRegion);
            m_shape.customRegion = nullptr;
        }

        if (m_hwnd && IsWindow(m_hwnd)) {
            SetWindowRgn(m_hwnd, nullptr, TRUE);
        }
    }

    // 更新窗口形状 - 修复 GDI 裁剪问题，优先使用 DWM
    void OtterWindow::UpdateWindowShape() {
        try {
            if (!m_hwnd || !m_hasCustomShape || !IsWindow(m_hwnd)) return;

            // 如果是圆角矩形，优先尝试使用 DWM 实现（Windows 11/10 风格），避免 GDI 裁剪
            if (m_shape.type == SHAPE_ROUND_RECT) {
                // Windows 11 DWM_WINDOW_CORNER_PREFERENCE
                // DWMWA_WINDOW_CORNER_PREFERENCE = 33
                // DWMWCP_ROUND = 2, DWMWCP_ROUNDSMALL = 3
                // 简单起见，如果 radius > 0，我们尝试开启 DWM 圆角
                // 注意：DwmSetWindowAttribute 需要 dwmapi.lib
                
                // 动态加载以兼容旧系统
                HMODULE hDwmapi = LoadLibrary(L"dwmapi.dll");
                if (hDwmapi) {
                    typedef HRESULT(WINAPI* PFN_DwmSetWindowAttribute)(HWND, DWORD, LPCVOID, DWORD);
                    PFN_DwmSetWindowAttribute pDwmSetWindowAttribute = 
                        (PFN_DwmSetWindowAttribute)GetProcAddress(hDwmapi, "DwmSetWindowAttribute");

                    if (pDwmSetWindowAttribute) {
                        DWORD DWMWA_WINDOW_CORNER_PREFERENCE = 33;
                        enum DWM_WINDOW_CORNER_PREFERENCE {
                            DWMWCP_DEFAULT = 0,
                            DWMWCP_DONOTROUND = 1,
                            DWMWCP_ROUND = 2,
                            DWMWCP_ROUNDSMALL = 3
                        };

                        DWM_WINDOW_CORNER_PREFERENCE preference = DWMWCP_ROUND;
                        if (m_shape.cornerRadius <= 0) preference = DWMWCP_DONOTROUND;
                        // 这里我们不区分 radius 大小，统一用 ROUND，或者你可以根据大小选择 ROUNDSMALL
                        
                        HRESULT hr = pDwmSetWindowAttribute(m_hwnd, DWMWA_WINDOW_CORNER_PREFERENCE, &preference, sizeof(preference));
                        
                        FreeLibrary(hDwmapi);

                        if (SUCCEEDED(hr)) {
                            // DWM 设置成功，我们需要清除之前的 GDI Region，否则窗口会被旧 Region 裁剪
                            SetWindowRgn(m_hwnd, nullptr, TRUE);
                            if (m_shape.customRegion) {
                                DeleteObject(m_shape.customRegion);
                                m_shape.customRegion = nullptr;
                            }
                            return; // 成功使用 DWM，不再应用 GDI Region
                        }
                    } else {
                        FreeLibrary(hDwmapi);
                    }
                }
            }

            // 如果 DWM 失败或不是圆角矩形，回退到 GDI Region (会裁剪窗口内容)
            AutoDeleteRegion region(nullptr);

            switch (m_shape.type) {
            case SHAPE_ROUND_RECT:
                {
                    int scaledRadius = ScaleForDPI(m_shape.cornerRadius, m_hwnd);
                    region = AutoDeleteRegion(CreateRoundRectRgn(0, 0, m_wide + 1, m_tall + 1,
                        scaledRadius * 2, scaledRadius * 2));
                }
                break;

            case SHAPE_ELLIPSE:
                region = AutoDeleteRegion(CreateEllipticRgn(0, 0, m_wide, m_tall));
                break;

            case SHAPE_CUSTOM:
                if (!m_shape.points.empty()) {
                    region = AutoDeleteRegion(CreatePolygonRgn(m_shape.points.data(),
                        (int)m_shape.points.size(), WINDING));
                }
                break;

            case SHAPE_RECTANGLE:
            default:
                // 
                break;
            }

            if (region.Get()) {
                if (m_shape.customRegion) {
                    DeleteObject(m_shape.customRegion);
                }
                m_shape.customRegion = region.Release(); //  Release 
                SetWindowRgn(m_hwnd, m_shape.customRegion, TRUE);
            }
        }
        catch (...) {
            // 
        }
    }

    // /
    void OtterWindow::EnableLayeredWindow(bool enable) {
        if (!m_hwnd || !IsWindow(m_hwnd)) return;

        DWORD exStyle = GetWindowLong(m_hwnd, GWL_EXSTYLE);
        if (enable) {
            exStyle |= WS_EX_LAYERED;
        }
        else {
            exStyle &= ~WS_EX_LAYERED;
        }
        SetWindowLong(m_hwnd, GWL_EXSTYLE, exStyle);
        m_isLayered = enable;

        if (enable) {
            SetLayeredAttributes(m_layeredAttribs.opacity,
                m_layeredAttribs.colorKey, m_layeredAttribs.flags);
        }
    }

    // 
    void OtterWindow::SetLayeredAttributes(BYTE opacity, COLORREF colorKey, DWORD flags) {
        m_layeredAttribs.opacity = opacity;
        m_layeredAttribs.colorKey = colorKey;
        m_layeredAttribs.flags = flags;

        if (m_hwnd && m_isLayered && IsWindow(m_hwnd)) {
            SetLayeredWindowAttributes(m_hwnd, colorKey, opacity, flags);
        }
    }

    //  - 
    HWND OtterWindow::CreateChildWindow(int id, const std::wstring& className,
        const std::wstring& title, int x, int y,
        int width, int height, DWORD style, DWORD exStyle) {
        try {
            if (!m_hwnd || !IsWindow(m_hwnd)) return nullptr;

            // DPI
            x = ScaleForDPI(x, m_hwnd);
            y = ScaleForDPI(y, m_hwnd);
            width = ScaleForDPI(width, m_hwnd);
            height = ScaleForDPI(height, m_hwnd);

            // 
            WNDCLASSEX wc = {};
            wc.cbSize = sizeof(WNDCLASSEX);
            wc.style = CS_HREDRAW | CS_VREDRAW;
            wc.lpfnWndProc = ChildStaticWndProc;
            wc.hInstance = m_hInstance;
            wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
            wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
            wc.lpszClassName = className.c_str();

            RegisterClassEx(&wc);

            HWND childHwnd = CreateWindowEx(
                exStyle,
                className.c_str(),
                title.c_str(),
                style,
                x, y, width, height,
                m_hwnd,
                nullptr,
                m_hInstance,
                this
            );

            if (childHwnd) {
                ChildWindowInfo info;
                info.hwnd = childHwnd;
                info.className = className;
                info.title = title;
                info.id = id;

                m_childWindows[id] = info;

                std::lock_guard<std::recursive_mutex> lock(g_windowMapMutex);
                g_childWindowMap[childHwnd] = this;
            }

            return childHwnd;
        }
        catch (...) {
            return nullptr;
        }
    }

    // 
    bool OtterWindow::DestroyChildWindow(int id) {
        try {
            auto it = m_childWindows.find(id);
            if (it != m_childWindows.end() && IsWindow(it->second.hwnd)) {
                std::lock_guard<std::recursive_mutex> lock(g_windowMapMutex);
                g_childWindowMap.erase(it->second.hwnd);
                DestroyWindow(it->second.hwnd);
                m_childWindows.erase(it);
                return true;
            }
            return false;
        }
        catch (...) {
            return false;
        }
    }

    // 
    void OtterWindow::SetChildWindowCallback(int id, ChildWindowCallback callback) {
        auto it = m_childWindows.find(id);
        if (it != m_childWindows.end()) {
            m_childCallbacks[it->second.hwnd] = callback;
        }
    }

    // 
    void OtterWindow::SetParentWindow(HWND parent) {
        if (m_hwnd && IsWindow(m_hwnd)) {
            SetWindowLongPtr(m_hwnd, GWLP_HWNDPARENT, (LONG_PTR)parent);
        }
    }

    // 
    void OtterWindow::RemoveParent() {
        if (m_hwnd && IsWindow(m_hwnd)) {
            SetWindowLongPtr(m_hwnd, GWLP_HWNDPARENT, 0);
        }
    }

    //  - 
    int OtterWindow::Run() {
        if (!m_hwnd || !IsWindow(m_hwnd)) {
            return -1;
        }

        MSG msg = {};
        auto lastTime = std::chrono::high_resolution_clock::now();

        // 
        while (msg.message != WM_QUIT) {
            if (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) {
                TranslateMessage(&msg);
                DispatchMessage(&msg);
            }
            else {
                try {
                    // 
                    auto currentTime = std::chrono::high_resolution_clock::now();
                    double deltaTime = std::chrono::duration<double>(currentTime - lastTime).count();
                    lastTime = currentTime;

                    // 
                    if (m_updateCallback) {
                        m_updateCallback(deltaTime);
                    }

                    // 
                    if (m_drawCallback) {
                        PAINTSTRUCT ps;
                        HDC hdc = BeginPaint(m_hwnd, &ps);
                        if (hdc) {
                            m_drawCallback(hdc);
                            EndPaint(m_hwnd, &ps);
                        }
                    }
                }
                catch (const std::exception& e) {
                    OutputDebugStringA(("OtterWindow::Run update error: " + std::string(e.what())).c_str());
                }
                catch (...) {
                    OutputDebugStringA("OtterWindow::Run update unknown error");
                }
            }
        }

        return (int)msg.wParam;
    }

    // 
    bool OtterWindow::CheckDoubleClick(int button, int x, int y) {
        auto currentTime = std::chrono::steady_clock::now();
        auto timeDiff = std::chrono::duration_cast<std::chrono::milliseconds>(
            currentTime - m_lastClickTime).count();

        // 500ms
        const int doubleClickTime = 500;
        const int doubleClickDistance = 5;

        if (timeDiff < doubleClickTime &&
            button == m_lastClickButton &&
            abs(x - m_lastClickPos.x) < doubleClickDistance &&
            abs(y - m_lastClickPos.y) < doubleClickDistance) {

            m_clickCount++;
            if (m_clickCount == 2) {
                m_clickCount = 0;
                return true;
            }
        }
        else {
            m_clickCount = 1;
        }

        m_lastClickTime = currentTime;
        m_lastClickButton = button;
        m_lastClickPos.x = x;
        m_lastClickPos.y = y;

        return false;
    }

    //  - 
    LRESULT CALLBACK OtterWindow::StaticWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
        OtterWindow* window = nullptr;

        if (msg == WM_NCCREATE) {
            // 
            CREATESTRUCT* createStruct = reinterpret_cast<CREATESTRUCT*>(lParam);
            window = static_cast<OtterWindow*>(createStruct->lpCreateParams);
            SetWindowLongPtr(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(window));

            if (window) {
                window->m_hwnd = hwnd;  // 

                std::lock_guard<std::recursive_mutex> lock(g_windowMapMutex);
                g_windowMap[hwnd] = window;
            }
        }
        else {
            // 
            std::lock_guard<std::recursive_mutex> lock(g_windowMapMutex);
            auto it = g_windowMap.find(hwnd);
            if (it != g_windowMap.end()) {
                window = it->second;
            }
        }

        // 
        if (window) {
            try {
                return window->InstanceWndProc(hwnd, msg, wParam, lParam);
            }
            catch (const std::exception& e) {
                OutputDebugStringA(("StaticWndProc error: " + std::string(e.what())).c_str());
            }
            catch (...) {
                OutputDebugStringA("StaticWndProc unknown error");
            }
        }

        return DefWindowProc(hwnd, msg, wParam, lParam);
    }

    // 
    LRESULT CALLBACK OtterWindow::ChildStaticWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
        OtterWindow* parentWindow = nullptr;

        if (msg == WM_NCCREATE) {
            CREATESTRUCT* createStruct = reinterpret_cast<CREATESTRUCT*>(lParam);
            parentWindow = static_cast<OtterWindow*>(createStruct->lpCreateParams);
            SetWindowLongPtr(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(parentWindow));

            std::lock_guard<std::recursive_mutex> lock(g_windowMapMutex);
            g_childWindowMap[hwnd] = parentWindow;
        }
        else {
            std::lock_guard<std::recursive_mutex> lock(g_windowMapMutex);
            auto it = g_childWindowMap.find(hwnd);
            if (it != g_childWindowMap.end()) {
                parentWindow = it->second;
            }
        }

        if (parentWindow) {
            try {
                return parentWindow->ChildInstanceWndProc(hwnd, msg, wParam, lParam);
            }
            catch (...) {
                // 
            }
        }

        return DefWindowProc(hwnd, msg, wParam, lParam);
    }

    // 
    LRESULT OtterWindow::ChildInstanceWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
        // 
        auto callbackIt = m_childCallbacks.find(hwnd);
        if (callbackIt != m_childCallbacks.end()) {
            try {
                if (callbackIt->second(hwnd, msg, wParam, lParam)) {
                    return 0;
                }
            }
            catch (...) {
                // 
            }
        }

        return DefWindowProc(hwnd, msg, wParam, lParam);
    }

    //  - 
    LRESULT OtterWindow::InstanceWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
        try {
            switch (msg) {
            case WM_PAINT: {
                PAINTSTRUCT ps;
                HDC hdc = BeginPaint(hwnd, &ps);

                // 
                if (m_drawCallback && hdc) {
                    m_drawCallback(hdc);
                }

                EndPaint(hwnd, &ps);
                return 0;
            }

            case WM_DPICHANGED: {
                // DPI
                int newDPI = HIWORD(wParam);
                float newScale = newDPI / 96.0f;

                // 
                RECT* suggestedRect = (RECT*)lParam;
                SetWindowPos(hwnd, nullptr,
                    suggestedRect->left, suggestedRect->top,
                    suggestedRect->right - suggestedRect->left,
                    suggestedRect->bottom - suggestedRect->top,
                    SWP_NOZORDER | SWP_NOACTIVATE);
                return 0;
            }

            case WM_SIZE: {
                m_wide = LOWORD(lParam);
                m_tall = HIWORD(lParam);

                // 
                if (m_hasCustomShape) {
                    UpdateWindowShape();
                }

                // 
                if (m_windowCallback) {
                    WindowEvent event;
                    event.width = m_wide;
                    event.height = m_tall;
                    event.minimized = (wParam == SIZE_MINIMIZED);
                    event.maximized = (wParam == SIZE_MAXIMIZED);
                    event.closed = false;
                    event.focused = (GetForegroundWindow() == hwnd);
                    event.moved = false;
                    event.resized = true;
                    m_windowCallback(event);
                }
                return 0;
            }

            case WM_MOVE: {
                // 
                if (m_windowCallback) {
                    WindowEvent event;
                    event.width = m_wide;
                    event.height = m_tall;
                    event.minimized = false;
                    event.maximized = false;
                    event.closed = false;
                    event.focused = (GetForegroundWindow() == hwnd);
                    event.moved = true;
                    event.resized = false;
                    m_windowCallback(event);
                }
                return 0;
            }

                                    case WM_NCCALCSIZE: {
                // 处理无边框窗口的客户区大小计算，去除系统强制的边框
                if (wParam && (m_style & BORDERLESS)) {
                    if (IsMaximized(hwnd)) {
                        // 最大化时调整客户区，避免超出屏幕
                        NCCALCSIZE_PARAMS* params = (NCCALCSIZE_PARAMS*)lParam;
                        HMONITOR hMonitor = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
                        MONITORINFO mi = { sizeof(mi) };
                        GetMonitorInfo(hMonitor, &mi);
                        params->rgrc[0] = mi.rcWork;
                    }
                    return 0; // 返回 0 表示我们已经处理了客户区大小，不需要默认边框
                }
                break;
            }

            case WM_GETMINMAXINFO: {
                MINMAXINFO* mmi = (MINMAXINFO*)lParam;
                // 1. 设置最小窗口限制
                int minW = ScaleForDPI(m_minWidth, hwnd);
                int minH = ScaleForDPI(m_minHeight, hwnd);
                if (mmi) {
                    mmi->ptMinTrackSize.x = minW;
                    mmi->ptMinTrackSize.y = minH;

                    // 2. 显式取消最大窗口限制（设置为系统允许的最大值）
                    // 确保可以无限拉伸（至少到系统支持的最大值）
                    mmi->ptMaxTrackSize.x = GetSystemMetrics(SM_CXMAXTRACK) + 5000;
                    mmi->ptMaxTrackSize.y = GetSystemMetrics(SM_CYMAXTRACK) + 5000;

                    // 3. 无边框窗口最大化逻辑修复：确保最大化时使用工作区大小
                    if (m_style & BORDERLESS) {
                        HMONITOR hMonitor = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
                        MONITORINFO mi = { sizeof(mi) };
                        GetMonitorInfo(hMonitor, &mi);

                        // 设置最大化时的位置和大小
                        mmi->ptMaxPosition.x = std::abs(mi.rcWork.left - mi.rcMonitor.left);
                        mmi->ptMaxPosition.y = std::abs(mi.rcWork.top - mi.rcMonitor.top);
                        mmi->ptMaxSize.x = std::abs(mi.rcWork.right - mi.rcWork.left);
                        mmi->ptMaxSize.y = std::abs(mi.rcWork.bottom - mi.rcWork.top);
                    }
                }
                return 0;
            }

            case WM_NCHITTEST: {
                // 无边框窗口启用原生边缘拖动缩放
                if (m_style & BORDERLESS) {
                    POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
                    RECT rc;
                    GetWindowRect(hwnd, &rc);
                    int border = 8; // 边缘检测宽度（像素）

                    bool left = pt.x < rc.left + border;
                    bool right = pt.x >= rc.right - border;
                    bool top = pt.y < rc.top + border;
                    bool bottom = pt.y >= rc.bottom - border;

                    // 八方向缩放命中
                    if (top && left) return HTTOPLEFT;
                    if (top && right) return HTTOPRIGHT;
                    if (bottom && left) return HTBOTTOMLEFT;
                    if (bottom && right) return HTBOTTOMRIGHT;
                    if (top) return HTTOP;
                    if (bottom) return HTBOTTOM;
                    if (left) return HTLEFT;
                    if (right) return HTRIGHT;

                    // 非边缘：避免覆盖子控件交互，落到子控件则走默认处理
                    POINT clientPt = pt;
                    ScreenToClient(hwnd, &clientPt);
                    HWND hitChild = ChildWindowFromPointEx(hwnd, clientPt, CWP_SKIPINVISIBLE | CWP_SKIPDISABLED);
                    if (hitChild != nullptr && hitChild != hwnd) {
                        return DefWindowProc(hwnd, msg, wParam, lParam);
                    }

                    // 如果是在客户区（且不是边缘，也不是子控件），则返回 HTTRANSPARENT 实现鼠标穿透
                    // 这样鼠标消息会传递给下层窗口（即桌面或其他应用）
                    // 除非我们在后续需要支持拖动标题栏（当前代码是返回 HTCAPTION）
                    // 根据用户需求"全透明的地方为鼠标穿透"，我们应该返回 HTTRANSPARENT
                    return HTTRANSPARENT;
                }
                break;
            }

case WM_CLOSE: {
                bool allowClose = true;

                // 
                if (m_closeCallback) {
                    try {
                        allowClose = m_closeCallback();
                    }
                    catch (const std::exception& e) {
                        OutputDebugStringA(("Close callback error: " + std::string(e.what())).c_str());
                    }
                    catch (...) {
                        OutputDebugStringA("Close callback unknown error");
                    }
                }

                if (allowClose) {
                    // 
                    if (m_windowCallback) {
                        WindowEvent event;
                        event.width = m_wide;
                        event.height = m_tall;
                        event.minimized = false;
                        event.maximized = false;
                        event.closed = true;
                        event.focused = false;
                        event.moved = false;
                        event.resized = false;
                        m_windowCallback(event);
                    }

                    // 
                    DestroyWindow(hwnd);
                }
                // allowClosefalseWM_CLOSE
                return 0;
            }

            case WM_SETFOCUS: {
                if (m_focusCallback) {
                    m_focusCallback(true);
                }
                return 0;
            }

            case WM_KILLFOCUS: {
                if (m_focusCallback) {
                    m_focusCallback(false);
                }
                return 0;
            }

            case WM_LBUTTONDOWN:
            case WM_RBUTTONDOWN:
            case WM_MBUTTONDOWN:
            case WM_XBUTTONDOWN: {
                if (m_mouseCallback) {
                    int x = GET_X_LPARAM(lParam);
                    int y = GET_Y_LPARAM(lParam);
                    int button;

                    if (msg == WM_LBUTTONDOWN) button = 0;
                    else if (msg == WM_RBUTTONDOWN) button = 1;
                    else if (msg == WM_MBUTTONDOWN) button = 2;
                    else button = 2 + GET_XBUTTON_WPARAM(wParam); // XBUTTON1=3, XBUTTON2=4

                    bool doubleClick = CheckDoubleClick(button, x, y);

                    MouseEvent event;
                    event.x = x;
                    event.y = y;
                    event.button = button;
                    event.pressed = true;
                    event.wheelDelta = 0;
                    event.doubleClick = doubleClick;
                    event.clickCount = doubleClick ? 2 : 1;

                    m_mouseCallback(event);
                }
                return 0;
            }

            case WM_LBUTTONUP:
            case WM_RBUTTONUP:
            case WM_MBUTTONUP:
            case WM_XBUTTONUP: {
                if (m_mouseCallback) {
                    int x = GET_X_LPARAM(lParam);
                    int y = GET_Y_LPARAM(lParam);
                    int button;

                    if (msg == WM_LBUTTONUP) button = 0;
                    else if (msg == WM_RBUTTONUP) button = 1;
                    else if (msg == WM_MBUTTONUP) button = 2;
                    else button = 2 + GET_XBUTTON_WPARAM(wParam);

                    MouseEvent event;
                    event.x = x;
                    event.y = y;
                    event.button = button;
                    event.pressed = false;
                    event.wheelDelta = 0;
                    event.doubleClick = false;
                    event.clickCount = 1;
                    m_mouseCallback(event);
                }
                return 0;
            }

            case WM_LBUTTONDBLCLK:
            case WM_RBUTTONDBLCLK:
            case WM_MBUTTONDBLCLK:
            case WM_XBUTTONDBLCLK: {
                if (m_mouseCallback) {
                    int x = GET_X_LPARAM(lParam);
                    int y = GET_Y_LPARAM(lParam);
                    int button;

                    if (msg == WM_LBUTTONDBLCLK) button = 0;
                    else if (msg == WM_RBUTTONDBLCLK) button = 1;
                    else if (msg == WM_MBUTTONDBLCLK) button = 2;
                    else button = 2 + GET_XBUTTON_WPARAM(wParam);

                    MouseEvent event;
                    event.x = x;
                    event.y = y;
                    event.button = button;
                    event.pressed = true;
                    event.wheelDelta = 0;
                    event.doubleClick = true;
                    event.clickCount = 2;
                    m_mouseCallback(event);
                }
                return 0;
            }

            case WM_MOUSEMOVE: {
                if (m_mouseCallback) {
                    MouseEvent event;
                    event.x = GET_X_LPARAM(lParam);
                    event.y = GET_Y_LPARAM(lParam);
                    event.button = -1;
                    event.pressed = false;
                    event.wheelDelta = 0;
                    event.doubleClick = false;
                    event.clickCount = 0;
                    m_mouseCallback(event);
                }
                return 0;
            }

            case WM_MOUSEWHEEL: {
                if (m_mouseCallback) {
                    POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
                    ScreenToClient(hwnd, &pt);

                    MouseEvent event;
                    event.x = pt.x;
                    event.y = pt.y;
                    event.button = -1;
                    event.pressed = false;
                    event.wheelDelta = GET_WHEEL_DELTA_WPARAM(wParam);
                    event.doubleClick = false;
                    event.clickCount = 0;
                    m_mouseCallback(event);
                }
                return 0;
            }

            case WM_MOUSEHWHEEL: {
                if (m_mouseCallback) {
                    POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
                    ScreenToClient(hwnd, &pt);

                    MouseEvent event;
                    event.x = pt.x;
                    event.y = pt.y;
                    event.button = -1;
                    event.pressed = false;
                    event.wheelDelta = GET_WHEEL_DELTA_WPARAM(wParam);
                    event.doubleClick = false;
                    event.clickCount = 0;
                    m_mouseCallback(event);
                }
                return 0;
            }

            case WM_KEYDOWN:
            case WM_KEYUP:
            case WM_SYSKEYDOWN:
            case WM_SYSKEYUP: {
                if (m_keyCallback) {
                    KeyEvent event;
                    event.keyCode = (int)wParam;
                    event.pressed = (msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN);
                    event.alt = (GetKeyState(VK_MENU) & 0x8000) != 0;
                    event.ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
                    event.shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
                    event.repeat = (lParam & 0x40000000) != 0;
                    m_keyCallback(event);
                }
                return 0;
            }

            case WM_CHAR: {
                // 叜�在非 IME 组合状态下才��?WM_CHAR
                // 否则，IME 组合完成后会通过 WM_IME_COMPOSITION | GCS_RESULTSTR 消息发送最终字�?
                HIMC himc = ImmGetContext(hwnd);
                if (himc) {
                    // 检查是否有正在进�的组合字符串
                    if (ImmGetCompositionString(himc, GCS_COMPSTR, NULL, 0) > 0) {
                        ImmReleaseContext(hwnd, himc);
                        return 0; // 正在组合，忽�?WM_CHAR
                    }
                    ImmReleaseContext(hwnd, himc);
                }

                // 仅��?WM_CHAR 消息业�字�输入
                if (m_textInputCallback) {
                    wchar_t ch = (wchar_t)wParam;
                    // 过滤掉控制字符，如回�?13)和退�?8)，除非应用需要�理它�?
                    if (ch >= 32 || ch == 8 || ch == 13) {
                        std::wstring text(1, ch);
                        m_textInputCallback(text);
                    }
                }

                // WM_CHAR 消息通常用于字�输入，不应触�?m_keyCallback�?
                // 因为 WM_KEYDOWN/WM_KEYUP 已经处理了按锺�件�?
                // 如果需要，应��?WM_KEYDOWN/WM_KEYUP �理�?
                // 原�代码东� WM_CHAR 丰�用了 m_keyCallback，为了兼容性，
                // 暂时保留，但建��?WM_KEYDOWN/WM_KEYUP �理按锺�件�?
                if (m_keyCallback) {
                    KeyEvent event;
                    event.keyCode = (int)wParam;
                    event.pressed = true;
                    event.alt = (GetKeyState(VK_MENU) & 0x8000) != 0;
                    event.ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
                    event.shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
                    event.repeat = (lParam & 0x40000000) != 0;
                    m_keyCallback(event);
                }

                return 0;
            }

            case WM_DESTROY: {
                PostQuitMessage(0);
                return 0;
            }
            case WM_INPUTLANGCHANGE: {
                // 输入诨�改变
                return 0;
            }

            case WM_IME_SETCONTEXT: {
                // 允� IME 正常工作，不禁用默� UI
                // 如果需要自定义 IME UI，则需要在这里进�更�杂的处理
                // 暂时不修�?lParam，�系统使用默��?IME UI
                // lParam &= ~ISC_SHOWUIALL; // 移除禁用 IME UI 的代�?
                break;
            }

            case WM_IME_STARTCOMPOSITION: {
                // 开�?IME 组合
                if (m_imeCompositionCallback) {
                    m_imeCompositionCallback(L"", 0);
                }
                return 0;
            }

            case WM_IME_COMPOSITION: {
                // IME 组合更新
                HIMC himc = ImmGetContext(hwnd);
                if (himc) {
                    if (lParam & GCS_RESULTSTR) {
                        // 获取结果字��?
                        // dwSize 返回的是字节数，不包�?null 终��?
                        DWORD dwSize = ImmGetCompositionString(himc, GCS_RESULTSTR, NULL, 0);
                        if (dwSize > 0) {
                            // 轍��?wchar_t 的数�?(dwSize / sizeof(WCHAR)) + 1 (null 终��?
                            DWORD dwWCharCount = dwSize / sizeof(WCHAR);
                            LPWSTR lpstr = (LPWSTR)LocalAlloc(LPTR, (dwWCharCount + 1) * sizeof(WCHAR));
                            if (lpstr) {
                                // 硿�缓冲区大小��?
                                ImmGetCompositionString(himc, GCS_RESULTSTR, lpstr, dwSize);
                                lpstr[dwWCharCount] = L'\0'; // 硿� null 终�

                                if (m_textInputCallback) {
                                    m_textInputCallback(lpstr);
                                }

                                LocalFree(lpstr);
                            }
                        }

                        // 清除组合状�?
                        // ImmNotifyIME(himc, NI_COMPOSITIONSTR, CPS_COMPLETE, 0); // 这一步通常由系统在 WM_IME_ENDCOMPOSITION 或其他情况下臊�处理
                    }

                    if (lParam & GCS_COMPSTR) {
                        // 获取组合字��?
                        DWORD dwSize = ImmGetCompositionString(himc, GCS_COMPSTR, NULL, 0);
                        if (dwSize > 0) {
                            DWORD dwWCharCount = dwSize / sizeof(WCHAR);
                            LPWSTR lpstr = (LPWSTR)LocalAlloc(LPTR, (dwWCharCount + 1) * sizeof(WCHAR));
                            if (lpstr) {
                                ImmGetCompositionString(himc, GCS_COMPSTR, lpstr, dwSize);
                                lpstr[dwWCharCount] = L'\0'; // 硿� null 终�

                                // 获取光标位置
                                DWORD cursorPos = ImmGetCompositionString(himc, GCS_CURSORPOS, NULL, 0);

                                if (m_imeCompositionCallback) {
                                    m_imeCompositionCallback(lpstr, (int)cursorPos);
                                }

                                LocalFree(lpstr);
                            }
                        }
                    }

                    ImmReleaseContext(hwnd, himc);
                }
                return 0;
            }

            case WM_IME_ENDCOMPOSITION: {
                // 结束 IME 组合
                if (m_imeCompositionCallback) {
                    m_imeCompositionCallback(L"", 0);
                }
                return 0;
            }

            case WM_IME_NOTIFY: {
                switch (wParam) {
                case IMN_OPENCANDIDATE:
                case IMN_CHANGECANDIDATE:
                case IMN_CLOSECANDIDATE:
                    // 处理候选列�?
                    break;
                case IMN_SETCONVERSIONMODE:
                case IMN_SETOPENSTATUS:
                    // 轍�模式或打开状态改�?
                    break;
                }
                return 0;
            }
            }
        }
        catch (const std::exception& e) {
            OutputDebugStringA(("InstanceWndProc error: " + std::string(e.what())).c_str());
        }
        catch (...) {
            OutputDebugStringA("InstanceWndProc unknown error");
        }

        return DefWindowProc(hwnd, msg, wParam, lParam);
    }

    //  Otter_Windows.cpp  OtterWindow 

// 
    void OtterWindow::EnableFlagCheck(bool enable, bool* flagPtr) {
        std::lock_guard<std::mutex> lock(m_flagCheckMutex);

        if (enable) {
            if (m_flagCheckRunning) {
                return; // 
            }

            if (!flagPtr) {
                throw std::invalid_argument("Flag pointer cannot be null when enabling flag check");
            }

            m_flagCheckEnabled = true;
            m_flagPointer = flagPtr;
            m_flagCheckRunning = true;

            // 
            m_flagCheckThread = std::thread([this]() {
                while (m_flagCheckRunning) {
                    bool shouldClose = false;

                    {
                        std::lock_guard<std::mutex> lock(m_flagCheckMutex);
                        if (m_flagPointer && !(*m_flagPointer)) {
                            // false
                            shouldClose = true;
                        }
                    }

                    if (shouldClose) {
                        // UI
                        if (m_hwnd && IsWindow(m_hwnd)) {
                            // PostMessageUI
                            PostMessage(m_hwnd, WM_CLOSE, 0, 0);
                        }
                        break; // 
                    }

                    // 
                    std::this_thread::sleep_for(std::chrono::milliseconds(m_checkInterval));
                }

                // 
                std::lock_guard<std::mutex> lock(m_flagCheckMutex);
                m_flagCheckRunning = false;
                m_flagCheckEnabled = false;
                });

            // 
            // m_flagCheckThread.detach();
        }
        else {
            DisableFlagCheck();
        }
    }

    // 
    void OtterWindow::DisableFlagCheck() {
        {
            std::lock_guard<std::mutex> lock(m_flagCheckMutex);
            m_flagCheckEnabled = false;
            m_flagCheckRunning = false;
            m_flagPointer = nullptr;
        }

        // 
        if (m_flagCheckThread.joinable()) {
            m_flagCheckThread.join();
        }
    }

    void OtterWindow::EnableFlagCheck(bool enable, std::atomic<bool>* flagPtr) {
        std::lock_guard<std::mutex> lock(m_flagCheckMutex);

        if (enable) {
            if (m_flagCheckRunning) {
                return; // 
            }

            if (!flagPtr) {
                throw std::invalid_argument("Flag pointer cannot be null when enabling flag check");
            }

            m_flagCheckEnabled = true;
            m_atomicFlagPointer = flagPtr; // 
            m_flagCheckRunning = true;

            // 
            m_flagCheckThread = std::thread([this]() {
                while (m_flagCheckRunning) {
                    bool shouldClose = false;

                    {
                        std::lock_guard<std::mutex> lock(m_flagCheckMutex);
                        if (m_atomicFlagPointer && !(m_atomicFlagPointer->load())) {
                            // false
                            shouldClose = true;
                        }
                    }

                    if (shouldClose) {
                        // UI
                        if (m_hwnd && IsWindow(m_hwnd)) {
                            PostMessage(m_hwnd, WM_CLOSE, 0, 0);
                        }
                        break;
                    }

                    std::this_thread::sleep_for(std::chrono::milliseconds(m_checkInterval));
                }

                std::lock_guard<std::mutex> lock(m_flagCheckMutex);
                m_flagCheckRunning = false;
                m_flagCheckEnabled = false;
                });
        }
        else {
            DisableFlagCheck();
        }
    }

    // 
    void OtterWindow::SetCheckInterval(int milliseconds) {
        std::lock_guard<std::mutex> lock(m_flagCheckMutex);
        if (milliseconds < 10) {
            milliseconds = 10; // 10CPU
        }
        m_checkInterval = milliseconds;
    }


    // 吔�/禁用 IME
    void OtterWindow::EnableIME(bool enable) {
        m_imeEnabled = enable;
        if (m_hwnd && IsWindow(m_hwnd)) {
            if (enable) {
                // 创建 IME 上下�?
                HIMC himc = ImmGetContext(m_hwnd);
                if (himc) {
                    ImmSetOpenStatus(himc, TRUE);
                    ImmReleaseContext(m_hwnd, himc);
                }
            }
            else {
                // 关闭 IME
                HIMC himc = ImmGetContext(m_hwnd);
                if (himc) {
                    ImmSetOpenStatus(himc, FALSE);
                    ImmReleaseContext(m_hwnd, himc);
                }
            }
        }
    }

    // 设置文本输入回调
    void OtterWindow::SetTextInputCallback(TextInputCallback callback) {
        m_textInputCallback = callback;
    }

    // 设置 IME 组合回调
    void OtterWindow::SetIMECompositionCallback(IMECompositionCallback callback) {
        m_imeCompositionCallback = callback;
    }

    // 
    namespace WindowUtils {


    }

}
