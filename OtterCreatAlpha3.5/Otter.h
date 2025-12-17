#pragma once
#include <vector>    // 动态数组
#include <map>       // 关联容器
#include <thread>    // 多线程
#include <math.h>    // 数学函数库
#include <windows.h> // Windows API
#include <list>      // 链表
#include <stack>     // 栈
#include <string>    // 字符串
#include <functional> // 函数对象
#include <iostream>  // 输入输出流
#include <memory>    // 智能指针
#include <chrono>    // 时间库
#include <dwmapi.h>
#include <mutex>
#include <atomic>
#pragma comment(lib, "imm32.lib")

// Otter引擎的主命名空间
namespace Otter {


    // 工具函数
    namespace WindowUtils {
        inline void EnableDragToMove(HWND hwnd, bool enable = true) {
            if (enable) {
                SetWindowLongPtr(hwnd, GWLP_USERDATA, TRUE);
            }
            else {
                SetWindowLongPtr(hwnd, GWLP_USERDATA, FALSE);
            }
        }

        inline void SetWindowBlurBehind(HWND hwnd, bool enable = true) {
            DWM_BLURBEHIND bb = { 0 };
            bb.dwFlags = DWM_BB_ENABLE;
            bb.fEnable = enable;
            bb.hRgnBlur = NULL;
            DwmEnableBlurBehindWindow(hwnd, &bb);
        }

        inline void SetWindowShadow(HWND hwnd, bool enable = true) {
            if (enable) {
                DWORD style = GetWindowLong(hwnd, GWL_STYLE);
                SetWindowLong(hwnd, GWL_STYLE, style | WS_CAPTION | WS_SIZEBOX);
            }
        }

        inline POINT GetCursorPosition() {
            POINT pt;
            GetCursorPos(&pt);
            return pt;
        }

        inline void SetCursorPosition(int x, int y) {
            SetCursorPos(x, y);
        }

        inline void ClipCursorToWindow(HWND hwnd) {
            RECT rect;
            GetWindowRect(hwnd, &rect);
            ClipCursor(&rect);
        }

        inline void ReleaseCursor() {
            ClipCursor(nullptr);
        }

        // 启用DWM透明混合
        inline void EnableDWMTransparency(HWND hwnd, bool enable = true) {
            BOOL compositionEnabled = TRUE;
            DwmIsCompositionEnabled(&compositionEnabled);

            if (compositionEnabled && enable) {
                // 设置DWM窗口属性
                DWM_BLURBEHIND bb = { 0 };
                bb.dwFlags = DWM_BB_ENABLE | DWM_BB_BLURREGION;
                bb.fEnable = TRUE;
                bb.hRgnBlur = NULL;
                DwmEnableBlurBehindWindow(hwnd, &bb);

                // 设置窗口为支持透明混合
                DWORD exStyle = GetWindowLong(hwnd, GWL_EXSTYLE);
                SetWindowLong(hwnd, GWL_EXSTYLE, exStyle | WS_EX_LAYERED | WS_EX_COMPOSITED);
            }
        }

        // 设置窗口亚克力效果
        inline void SetWindowAcrylic(HWND hwnd, bool enable = true) {
            if (enable) {
                // Windows 11 亚克力效果
                DWM_SYSTEMBACKDROP_TYPE backdrop = DWMSBT_MAINWINDOW;
                DwmSetWindowAttribute(hwnd, DWMWA_SYSTEMBACKDROP_TYPE,
                    &backdrop, sizeof(backdrop));
            }
        }

        // 获取全局鼠标坐标（相对于屏幕）
        inline POINT GetGlobalCursorPosition() {
            POINT pt;
            GetCursorPos(&pt);
            return pt;
        }

        // 获取相对于指定窗口的鼠标坐标
        inline POINT GetCursorPositionRelativeToWindow(HWND hwnd) {
            POINT pt;
            GetCursorPos(&pt);
            ScreenToClient(hwnd, &pt);
            return pt;
        }

        // 获取鼠标坐标并转换为指定窗口的客户区坐标
        inline bool GetCursorPositionInWindow(HWND hwnd, int& x, int& y) {
            POINT pt;
            if (!GetCursorPos(&pt)) {
                return false;
            }

            if (!ScreenToClient(hwnd, &pt)) {
                return false;
            }

            x = pt.x;
            y = pt.y;
            return true;
        }

        // 检查鼠标是否在指定窗口内
        inline bool IsCursorInWindow(HWND hwnd) {
            POINT pt;
            GetCursorPos(&pt);

            RECT rect;
            GetWindowRect(hwnd, &rect);

            return PtInRect(&rect, pt);
        }

        // 检查鼠标是否在指定矩形区域内（屏幕坐标）
        inline bool IsCursorInRect(const RECT& rect) {
            POINT pt;
            GetCursorPos(&pt);
            return PtInRect(&rect, pt);
        }

        // 检查鼠标是否在指定矩形区域内（窗口客户区坐标）
        inline bool IsCursorInClientRect(HWND hwnd, const RECT& clientRect) {
            POINT pt;
            GetCursorPos(&pt);
            ScreenToClient(hwnd, &pt);

            return PtInRect(&clientRect, pt);
        }

        // 设置窗口鼠标穿透（点击穿透到后面的窗口）
        inline void EnableMousePenetration(HWND hwnd, bool enable = true) {
            LONG_PTR exStyle = GetWindowLongPtr(hwnd, GWL_EXSTYLE);

            if (enable) {
                // 添加鼠标穿透样式
                exStyle |= WS_EX_LAYERED | WS_EX_TRANSPARENT;
            }
            else {
                // 移除鼠标穿透样式
                exStyle &= ~WS_EX_TRANSPARENT;
                // 如不再需要分层窗口，也可移除 WS_EX_LAYERED
                // exStyle &= ~(WS_EX_LAYERED | WS_EX_TRANSPARENT);
            }

            SetWindowLongPtr(hwnd, GWL_EXSTYLE, exStyle);

            // 刷新窗口
            SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
                SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
        }

        // 设置窗口指定区域的鼠标穿透
        inline void SetMousePenetrationRegion(HWND hwnd, HRGN region) {
            // 设置分层窗口属性，指定穿透区域
            SetWindowRgn(hwnd, region, TRUE);

            // 确保窗口有分层样式
            LONG_PTR exStyle = GetWindowLongPtr(hwnd, GWL_EXSTYLE);
            exStyle |= WS_EX_LAYERED;
            SetWindowLongPtr(hwnd, GWL_EXSTYLE, exStyle);
        }

        // 创建圆形穿透区域
        inline HRGN CreateCircularPenetrationRegion(int x, int y, int radius) {
            return CreateEllipticRgn(x - radius, y - radius, x + radius, y + radius);
        }

        // 创建矩形穿透区域
        inline HRGN CreateRectangularPenetrationRegion(int x, int y, int width, int height) {
            return CreateRectRgn(x, y, x + width, y + height);
        }

        // 设置窗口完全鼠标穿透（整个窗口均可穿透）
        inline void SetFullWindowMousePenetration(HWND hwnd) {
            EnableMousePenetration(hwnd, true);
        }

        // 禁用鼠标穿透
        inline void DisableMousePenetration(HWND hwnd) {
            EnableMousePenetration(hwnd, false);
        }

        // 检查窗口是否启用了鼠标穿透
        inline bool IsMousePenetrationEnabled(HWND hwnd) {
            LONG_PTR exStyle = GetWindowLongPtr(hwnd, GWL_EXSTYLE);
            return (exStyle & WS_EX_TRANSPARENT) != 0;
        }
    } // namespace WindowUtils

   // 窗口样式枚举
    enum WindowStyle {
        WINDOWED = 0,           // 普通窗口
        FULLSCREEN = 1,         // 全屏
        BORDERLESS = 2,         // 无边框
        RESIZABLE = 4,          // 可调整大小
        ALWAYS_ON_TOP = 8,      // 始终置顶
        LAYERED = 16,           // 分层窗口（支持透明度）
        TRANSPARENTS = 32,      // 透明窗口
        NO_TASKBAR = 64,        // 不在任务栏显示
        TOOL_WINDOW = 128,      // 工具窗口
        D2D_RENDER = 256        // 使用D2D渲染
    };

    // 窗口形状枚举
    enum WindowShape {
        SHAPE_RECTANGLE = 0,    // 矩形
        SHAPE_ROUND_RECT = 1,   // 圆角矩形
        SHAPE_ELLIPSE = 2,      // 椭圆
        SHAPE_CUSTOM = 3        // 自定义形状
    };

    // 鼠标事件结构
    struct MouseEvent {
        int x, y;               // 鼠标坐标
        int button;             // 鼠标按键（0=左键，1=右键，2=中键）
        bool pressed;           // 是否按下
        int wheelDelta;         // 滚轮增量
        bool doubleClick;       // 是否双击
        int clickCount;         // 点击次数
    };

    // 键盘事件结构
    struct KeyEvent {
        int keyCode;            // 键码
        bool pressed;           // 是否按下
        bool alt;               // Alt键状态
        bool ctrl;              // Ctrl键状态
        bool shift;             // Shift键状态
        bool repeat;            // 是否重复按键
    };

    // 窗口事件结构
    struct WindowEvent {
        int width, height;      // 窗口大小
        bool minimized;         // 是否最小化
        bool maximized;         // 是否最大化
        bool closed;            // 是否关闭
        bool focused;           // 是否获得焦点
        bool moved;             // 是否移动
        bool resized;           // 是否调整大小
    };

    // 图标资源结构
    struct IconResource {
        HICON smallIcon;        // 小图标 (16x16)
        HICON largeIcon;        // 大图标 (32x32)
        HICON appIcon;          // 应用程序图标
    };

    // 窗口形状描述
    struct WindowShapeDesc {
        WindowShape type;               // 形状类型
        int cornerRadius;               // 圆角半径（仅对圆角矩形有效）
        std::vector<POINT> points;      // 自定义形状的点集
        HRGN customRegion;              // 自定义区域句柄
    };

    // 分层窗口属性
    struct LayeredWindowAttributes {
        BYTE opacity;           // 不透明度 (0-255)
        COLORREF colorKey;      // 颜色键
        DWORD flags;            // 标志位
    };

    // 子窗口信息
    struct ChildWindowInfo {
        HWND hwnd;              // 窗口句柄
        std::wstring className; // 窗口类名
        std::wstring title;     // 窗口标题
        int id;                 // 子窗口ID
    };

    // 回调函数类型定义
    using DrawCallback = std::function<void(HDC hdc)>;
    using MouseCallback = std::function<void(const MouseEvent&)>;
    using KeyCallback = std::function<void(const KeyEvent&)>;
    using WindowCallback = std::function<void(const WindowEvent&)>;
    using UpdateCallback = std::function<void(double deltaTime)>;
    using FocusCallback = std::function<void(bool gainedFocus)>;
    using ChildWindowCallback = std::function<bool(HWND childHwnd, UINT msg, WPARAM wParam, LPARAM lParam)>;
    using CloseCallback = std::function<bool()>; // 关闭回调：true允许关闭，false阻止关闭
    using TextInputCallback = std::function<void(const std::wstring& text)>;
    using IMECompositionCallback = std::function<void(const std::wstring& composition, int cursorPos)>;
    // 窗口类
    class OtterWindow {
    private:
        HWND m_hwnd;                    // 窗口句柄
        HINSTANCE m_hInstance;          // 应用实例
        int m_wide;                     // 窗口宽度（实例变量）
        int m_tall;                     // 窗口高度（实例变量）
        int m_minWidth;                 // 最小宽度
        int m_minHeight;                // 最小高度
        std::wstring m_title;           // 窗口标题
        std::wstring m_className;       // 窗口类名
        int m_style;                    // 窗口样式
        IconResource m_icons;           // 图标资源
        WindowShapeDesc m_shape;        // 窗口形状
        LayeredWindowAttributes m_layeredAttribs; // 分层属性
        bool m_isLayered;               // 是否为分层窗口
        bool m_hasCustomShape;          // 是否有自定义形状
        std::map<int, ChildWindowInfo> m_childWindows; // 子窗口映射
        std::map<HWND, ChildWindowCallback> m_childCallbacks; // 子窗口回调

        // 双击检测相关
        std::chrono::steady_clock::time_point m_lastClickTime;
        int m_clickCount;
        int m_lastClickButton;
        POINT m_lastClickPos;

        // 回调函数
        DrawCallback m_drawCallback;
        MouseCallback m_mouseCallback;
        KeyCallback m_keyCallback;
        WindowCallback m_windowCallback;
        UpdateCallback m_updateCallback;
        FocusCallback m_focusCallback;
        CloseCallback m_closeCallback; // 关闭回调


        // 标志位检测相关
        bool m_flagCheckEnabled;              // 是否启用标志位检测
        bool* m_flagPointer;                  // 普通bool标志位指针
        std::atomic<bool>* m_atomicFlagPointer; // 原子bool标志位指针
        int m_checkInterval;                  // 检测间隔（毫秒）
        std::thread m_flagCheckThread;        // 标志位检测线程
        std::atomic<bool> m_flagCheckRunning; // 检测线程运行状态
        std::mutex m_flagCheckMutex;          // 标志位检测互斥锁

        TextInputCallback m_textInputCallback;
        IMECompositionCallback m_imeCompositionCallback;
        bool m_imeEnabled;

        // 静态窗口过程函数
        static LRESULT CALLBACK StaticWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

        // 实例窗口过程函数
        LRESULT InstanceWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

        // 子窗口静态过程函数
        static LRESULT CALLBACK ChildStaticWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

        // 子窗口实例过程函数
        LRESULT ChildInstanceWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

        // 更新窗口形状
        void UpdateWindowShape();

        // 检测双击
        bool CheckDoubleClick(int button, int x, int y);

    public:
        // 构造函数与析构函数
        OtterWindow(int wide, int tall, const std::wstring& title,
            const std::wstring& className = L"", int style = WINDOWED);
        ~OtterWindow();

        // 窗口操作
        bool Create();                          // 创建窗口

        /**
         * @brief 显示窗口，并可选择在显示前延迟一段时间。
         *
         * @param delayMilliseconds (可选) 在显示窗口前等待的毫秒数。默认为0，即立即显示。
         *                          这个延迟对于集成了WebView2等需要时间进行初始渲染的控件非常有用，
         *                          可以有效避免窗口显示初期出现短暂的白屏或闪烁，提升用户体验。
         */
        void Show(int delayMilliseconds = 0); // 显示窗口
        void Hide();                            // 隐藏窗口
        void Close();                           // 关闭窗口
        void SetTitle(const std::wstring& title); // 设置窗口标题
        void Minimize();                        // 最小化窗口
        void Maximize();                        // 最大化窗口
        void Restore();                         // 恢复窗口

        // OtterWindow 类中添加
        bool IsWindowValid() const {
            return m_hwnd != nullptr && IsWindow(m_hwnd);
        }

        // 窗口样式设置
        void SetStyle(int style);               // 设置窗口样式
        void SetSize(int wide, int tall);       // 设置窗口大小
        void SetPosition(int x, int y);         // 设置窗口位置
        void SetOpacity(BYTE opacity);          // 设置窗口不透明度
        void SetAlwaysOnTop(bool onTop);        // 设置始终置顶

        // 图标设置
        bool SetIcon(HICON icon, bool smalle = false); // 设置图标
        bool SetIconFromFile(const std::wstring& filePath, int width = 0, int height = 0); // 从文件设置图标
        bool SetIconFromResource(int resourceId, bool smalle = false); // 从资源设置图标

        // 窗口形状设置
        void SetWindowShape(WindowShape shape, int cornerRadius = 10); // 设置窗口形状
        bool SetCustomShape(const std::vector<POINT>& points); // 设置自定义形状
        void ResetShape();                      // 重置为默认矩形形状

        // 标志位检测相关功能
        void EnableFlagCheck(bool enable, bool* flagPtr = nullptr);  // 启用标志位检测
        void EnableFlagCheck(bool enable, std::atomic<bool>* flagPtr = nullptr);// 添加重载版本支持 atomic<bool>
        void DisableFlagCheck();                                      // 禁用标志位检测
        void SetCheckInterval(int milliseconds);                     // 设置检测间隔
        bool IsFlagCheckEnabled() const { return m_flagCheckEnabled; } // 是否启用检测

        // 分层窗口功能
        void EnableLayeredWindow(bool enable);  // 启用/禁用分层窗口
        void SetLayeredAttributes(BYTE opacity, COLORREF colorKey = 0, DWORD flags = LWA_ALPHA); // 设置分层属性

        // 子窗口管理
        HWND CreateChildWindow(int id, const std::wstring& className, const std::wstring& title,
            int x, int y, int width, int height, DWORD style = WS_CHILD | WS_VISIBLE,
            DWORD exStyle = 0); // 创建子窗口
        bool DestroyChildWindow(int id);         // 销毁子窗口
        void SetChildWindowCallback(int id, ChildWindowCallback callback); // 设置子窗口回调

        void EnableIME(bool enable = true);
        void SetTextInputCallback(TextInputCallback callback);
        void SetIMECompositionCallback(IMECompositionCallback callback);
        bool IsIMEEnabled() const { return m_imeEnabled; }

        // 父窗口设置
        void SetParentWindow(HWND parent);       // 设置父窗口
        void RemoveParent();                     // 移除父窗口

        // 消息循环
        int Run();                              // 运行消息循环

        // 获取窗口信息
        int GetWide() const { return m_wide; }                   // 获取窗口宽度
        int GetTall() const { return m_tall; }                   // 获取窗口高度
        HWND GetHwnd() const { return m_hwnd; }                   // 获取窗口句柄
        const std::wstring& GetClassName() const { return m_className; } // 获取窗口类名
        bool IsRunning() const { return m_hwnd != nullptr && IsWindow(m_hwnd); } // 窗口是否在运行

        // 直接在头文件中实现的函数
        bool IsMinimized() const {
            if (!m_hwnd || !IsWindow(m_hwnd)) return false;
            return ::IsIconic(m_hwnd);
        }

        bool IsMaximized() const {
            if (!m_hwnd || !IsWindow(m_hwnd)) return false;
            return ::IsZoomed(m_hwnd);
        }

        bool IsFocused() const {
            if (!m_hwnd || !IsWindow(m_hwnd)) return false;
            return GetForegroundWindow() == m_hwnd;
        }

        // 设置回调函数
        void SetDrawCallback(DrawCallback callback) { m_drawCallback = callback; }
        void SetMouseCallback(MouseCallback callback) { m_mouseCallback = callback; }
        void SetKeyCallback(KeyCallback callback) { m_keyCallback = callback; }
        void SetWindowCallback(WindowCallback callback) { m_windowCallback = callback; }
        void SetUpdateCallback(UpdateCallback callback) { m_updateCallback = callback; }
        void SetFocusCallback(FocusCallback callback) { m_focusCallback = callback; }
        void SetCloseCallback(CloseCallback callback) { m_closeCallback = callback; }

        // 实用函数
        void RequestRedraw() {
            if (m_hwnd && IsWindow(m_hwnd)) {
                InvalidateRect(m_hwnd, nullptr, FALSE);
            }
        }

        double GetTime() const {
            static auto startTime = std::chrono::high_resolution_clock::now();
            auto currentTime = std::chrono::high_resolution_clock::now();
            return std::chrono::duration<double>(currentTime - startTime).count();
        }

        void BringToFront() {
            if (m_hwnd && IsWindow(m_hwnd)) {
                SetForegroundWindow(m_hwnd);
                BringWindowToTop(m_hwnd);
            }
        }

        void FlashWindow(bool flash) {
            if (m_hwnd && IsWindow(m_hwnd)) {
                ::FlashWindow(m_hwnd, flash);
            }
        }

        void CenterOnScreen() {
            if (!m_hwnd || !IsWindow(m_hwnd)) return;

            RECT rect;
            GetWindowRect(m_hwnd, &rect);
            int windowWidth = rect.right - rect.left;
            int windowHeight = rect.bottom - rect.top;

            int screenWidth = GetSystemMetrics(SM_CXSCREEN);
            int screenHeight = GetSystemMetrics(SM_CYSCREEN);

            int x = (screenWidth - windowWidth) / 2;
            int y = (screenHeight - windowHeight) / 2;

            SetPosition(x, y);
        }

        void EnableMousePenetration(bool enable = true) {
            if (m_hwnd && IsWindow(m_hwnd)) {
                Otter::WindowUtils::EnableMousePenetration(m_hwnd, enable);
            }
        }

        // 设置完全鼠标穿透
        void SetFullMousePenetration() {
            if (m_hwnd && IsWindow(m_hwnd)) {
                Otter::WindowUtils::SetFullWindowMousePenetration(m_hwnd);
            }
        }

        // 禁用鼠标穿透
        void DisableMousePenetration() {
            if (m_hwnd && IsWindow(m_hwnd)) {
                Otter::WindowUtils::DisableMousePenetration(m_hwnd);
            }
        }

        // 检查是否启用了鼠标穿透
        bool IsMousePenetrationEnabled() const {
            if (m_hwnd && IsWindow(m_hwnd)) {
                return Otter::WindowUtils::IsMousePenetrationEnabled(m_hwnd);
            }
            return false;
        }

        // 设置自定义穿透区域
        void SetMousePenetrationRegion(HRGN region) {
            if (m_hwnd && IsWindow(m_hwnd)) {
                Otter::WindowUtils::SetMousePenetrationRegion(m_hwnd, region);
            }
        }

        // 启用DWM全透明玻璃效果 (推荐的透明方式)
        void EnableBorderlessGlass() {
            if (m_hwnd && IsWindow(m_hwnd)) {
                MARGINS margins = { -1 };
                DwmExtendFrameIntoClientArea(m_hwnd, &margins);
            }
        }
    };

   
}

