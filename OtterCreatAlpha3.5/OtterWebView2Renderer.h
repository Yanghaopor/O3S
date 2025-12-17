#pragma once
#include "Otter.h"
#include "Otter2D.h"
#include <Windows.h>
#include <Unknwn.h>
#include <ObjIdl.h>
#include <WebView2.h>
#include <WebView2EnvironmentOptions.h>
#include <wrl/client.h>
#include <wrl/event.h>
#include <functional>
#include <algorithm>
#include <map>
#include <shlwapi.h>
#pragma comment(lib, "shlwapi.lib")
#include "../tool.h"
#include <nlohmann/json.hpp>

// 如果使用WIL库，包含这个头文件
// #include <wil/com.h>

namespace OtterWeb{

    // 简化回调包装器
    template<typename Interface, typename F>
    class SimpleCallback : public Microsoft::WRL::RuntimeClass<
        Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>,
        Interface> {
    private:
        F m_func;

    public:
        SimpleCallback(F&& func) : m_func(std::forward<F>(func)) {}

        // 为不同接口特化Invoke方法
        HRESULT Invoke(HRESULT result, ICoreWebView2Environment* environment) {
            return m_func(result, environment);
        }

        HRESULT Invoke(HRESULT result, ICoreWebView2Controller* controller) {
            return m_func(result, controller);
        }

        HRESULT Invoke(HRESULT errorCode, LPCWSTR resultObjectAsJson) {
            return m_func(errorCode, resultObjectAsJson);
        }

        HRESULT Invoke(ICoreWebView2* sender, ICoreWebView2NewWindowRequestedEventArgs* args) {
            return m_func(sender, args);
        }

        HRESULT Invoke(ICoreWebView2* sender, ICoreWebView2WebMessageReceivedEventArgs* args) {
            return m_func(sender, args);
        }

        HRESULT Invoke(ICoreWebView2* sender, ICoreWebView2WebResourceRequestedEventArgs* args) {
            return m_func(sender, args);
        }
    };

    class OtterWebView2Renderer {
    private:
        HWND m_hWnd;                        // 父窗口句柄
        RECT m_rect;                        // 渲染区域
        bool m_isVisible = true;            // 是否可见

        // WebView2相关
        Microsoft::WRL::ComPtr<ICoreWebView2> m_webView;
        Microsoft::WRL::ComPtr<ICoreWebView2Controller> m_webViewController;
        Microsoft::WRL::ComPtr<ICoreWebView2Environment> m_webViewEnvironment;
        bool m_isInitialized = false;

        // 透明支持
        bool m_transparentBackground = false;
        D2D1_COLOR_F m_backgroundColor = D2D1::ColorF(0, 0, 0, 0);

        // 鼠标穿透支持
        bool m_mouseTransparent = false;

        // 2D渲染器引用
        Otter::Graphics2D::Renderer* m_renderer = nullptr;
        std::wstring m_assetsFolder;
        std::wstring m_virtualHostPath; // 存储虚拟主机的本地路径

        // 虚拟鼠标支持
        bool m_virtualMouseEnabled = false;
        bool m_virtualMouseWasDown = false;

        // 环境创建回调
        HRESULT OnEnvironmentCreated(HRESULT result, ICoreWebView2Environment* env) {
            if (FAILED(result) || !env) {
                std::wstring errorMsg = L"WebView2环境创建失败: HRESULT=" + std::to_wstring(result);
				std::wcout << errorMsg << std::endl;
                OutputDebugString(errorMsg.c_str());

                // 尝试使用备用方法创建环境
                return CreateCoreWebView2Environment(
                    Microsoft::WRL::Make<SimpleCallback<
                    ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler,
                    std::function<HRESULT(HRESULT, ICoreWebView2Environment*)>>>(
                        [this](HRESULT result2, ICoreWebView2Environment* env2) -> HRESULT {
                            return OnEnvironmentCreated(result2, env2);
                        }).Get());
            }

            m_webViewEnvironment = env;
            std::wcout << L"WebView2环境创建成功" << std::endl;

            WCHAR cwd[MAX_PATH];
            GetCurrentDirectory(MAX_PATH, cwd);
            std::wstring pageFolder = std::wstring(cwd) + L"\\Page";
            if (GetFileAttributes(pageFolder.c_str()) == INVALID_FILE_ATTRIBUTES) pageFolder = std::wstring(cwd) + L"\\..\\Page";
            if (GetFileAttributes(pageFolder.c_str()) == INVALID_FILE_ATTRIBUTES) pageFolder = std::wstring(cwd) + L"\\..\\..\\Page";
            m_assetsFolder = pageFolder;

            return env->CreateCoreWebView2Controller(
                m_hWnd,
                Microsoft::WRL::Make<SimpleCallback<
                ICoreWebView2CreateCoreWebView2ControllerCompletedHandler,
                std::function<HRESULT(HRESULT, ICoreWebView2Controller*)>>>(
                    [this](HRESULT result, ICoreWebView2Controller* controller) -> HRESULT {
                        return OnControllerCreated(result, controller);
                    }).Get());
        }

        // 更新WebView2控件的位置和大小
        void UpdateWebViewBounds() {
            if (m_webViewController) {
                m_webViewController->put_Bounds(m_rect);
            }
        }

        // 更新透明背景
        void UpdateTransparency() {
            if (!m_webViewController || !m_webView) return;

            // 设置WebView2背景颜色
            COREWEBVIEW2_COLOR color;
            color.A = static_cast<BYTE>(m_backgroundColor.a * 255);
            color.R = static_cast<BYTE>(m_backgroundColor.r * 255);
            color.G = static_cast<BYTE>(m_backgroundColor.g * 255);
            color.B = static_cast<BYTE>(m_backgroundColor.b * 255);

            Microsoft::WRL::ComPtr<ICoreWebView2Controller2> controller2;
            if (SUCCEEDED(m_webViewController.As(&controller2))) {
                controller2->put_DefaultBackgroundColor(color);
            }

            // 更新鼠标穿透状态
            UpdateMouseTransparency();
        }

        // 更新鼠标穿透状态
        void UpdateMouseTransparency() {
            if (!m_webViewController) return;

            HWND hWndWebView = nullptr;
            m_webViewController->get_ParentWindow(&hWndWebView);
            if (!hWndWebView) return;

            LONG_PTR exStyle = GetWindowLongPtr(hWndWebView, GWL_EXSTYLE);
            if (m_mouseTransparent) {
                exStyle |= WS_EX_TRANSPARENT;
            }
            else {
                exStyle &= ~WS_EX_TRANSPARENT;
            }
            SetWindowLongPtr(hWndWebView, GWL_EXSTYLE, exStyle);
            SetWindowPos(hWndWebView, nullptr, 0, 0, 0, 0,
                SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
        }

        // 初始化回调
        std::function<void()> m_initializedCallback;

        // JavaScript回调映射
        std::map<std::wstring, std::function<void(const std::wstring&)>> m_scriptCallbacks;

        // 数据接收回调
        std::function<void(const std::wstring&)> m_dataReceivedCallback;

    public:
        // 构造函数
        OtterWebView2Renderer(HWND hWnd, const RECT& rect, Otter::Graphics2D::Renderer* renderer = nullptr)
            : m_hWnd(hWnd), m_rect(rect), m_renderer(renderer) {
            Initialize();
        }

        ~OtterWebView2Renderer() {
            if (m_webViewController) {
                m_webViewController->Close();
            }
        }

        // 初始化WebView2环境
        bool Initialize() {
            std::cout << "开始初始化WebView2环境..." << std::endl;

            WCHAR userDataFolder[MAX_PATH];
            GetCurrentDirectory(MAX_PATH, userDataFolder);
            wcscat_s(userDataFolder, L"\\WebView2Data");

            std::wcout << L"用户数据文件夹: " << userDataFolder << std::endl;

            HRESULT hr = CreateCoreWebView2EnvironmentWithOptions(
                nullptr,    // 使用默认浏览器数据目录
                userDataFolder,    // 用户数据文件夹
                nullptr,    // 环境选项
                Microsoft::WRL::Make<SimpleCallback<
                ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler,
                std::function<HRESULT(HRESULT, ICoreWebView2Environment*)>>>(
                    [this](HRESULT result, ICoreWebView2Environment* env) -> HRESULT {
                        std::wcout << L"环境创建回调: HRESULT=" << result << std::endl;
                        return OnEnvironmentCreated(result, env);
                    }).Get());

            if (FAILED(hr)) {
                std::wcout << L"创建WebView2环境失败: HRESULT=" << hr << std::endl;
            }
            else {
                std::wcout << L"WebView2环境创建请求已发送" << std::endl;
            }

            return SUCCEEDED(hr);
        }

        // 控制器创建回调
        HRESULT OnControllerCreated(HRESULT result, ICoreWebView2Controller* controller) {
            if (result != S_OK || !controller) return result;

            m_webViewController = controller;
            m_webViewController->get_CoreWebView2(&m_webView);

            // 修复：同步父窗口的 WS_EX_TRANSPARENT 样式
            // 如果父窗口已经设置了鼠标穿透，渲染器应该尊重它，而不是重置
            LONG_PTR exStyle = GetWindowLongPtr(m_hWnd, GWL_EXSTYLE);
            if (exStyle & WS_EX_TRANSPARENT) {
                m_mouseTransparent = true;
            }

            UpdateWebViewBounds();
            UpdateTransparency();

            // 配置WebView2设置
            Microsoft::WRL::ComPtr<ICoreWebView2Settings> settings;
            m_webView->get_Settings(&settings);
            if (settings) {
                settings->put_AreDevToolsEnabled(TRUE);
                settings->put_IsStatusBarEnabled(FALSE);

                // 启用透明支持
                Microsoft::WRL::ComPtr<ICoreWebView2Settings2> settings2;
                if (SUCCEEDED(settings.As(&settings2))) {
                    settings2->put_IsWebMessageEnabled(TRUE);
                }
            }

            // 处理新窗口请求 - 在当前窗口打开
            m_webView->add_NewWindowRequested(
                Microsoft::WRL::Make<SimpleCallback<
                ICoreWebView2NewWindowRequestedEventHandler,
                std::function<HRESULT(ICoreWebView2*, ICoreWebView2NewWindowRequestedEventArgs*)>>>(
                    [this](ICoreWebView2* sender, ICoreWebView2NewWindowRequestedEventArgs* args) -> HRESULT {
                        LPWSTR uri = nullptr;
                        args->get_Uri(&uri);
                        if (uri) {
                            m_webView->Navigate(uri);
                            args->put_Handled(TRUE);
                            CoTaskMemFree(uri);
                        }
                        return S_OK;
                    }).Get(),
                        nullptr);

            // 强制链接在当前窗口打开
            ForceLinksToOpenInCurrentWindow();

            // 重写window.open
            OverrideWindowOpen();

            // 设置Web消息接收处理
            m_webView->add_WebMessageReceived(
                Microsoft::WRL::Make<SimpleCallback<
                ICoreWebView2WebMessageReceivedEventHandler,
                std::function<HRESULT(ICoreWebView2*, ICoreWebView2WebMessageReceivedEventArgs*)>>>(
                    [this](ICoreWebView2* sender, ICoreWebView2WebMessageReceivedEventArgs* args) -> HRESULT {
                        LPWSTR message = nullptr;
                        args->TryGetWebMessageAsString(&message);
                        if (message) {
                            // 处理来自JavaScript的消息
                            HandleWebMessage(message);
                            CoTaskMemFree(message);
                        }
                        return S_OK;
                    }).Get(),
                        nullptr);

            m_isInitialized = true;

            // 过滤 appassets 资源到本地拦截器
            m_webView->AddWebResourceRequestedFilter(L"https://appassets/*", COREWEBVIEW2_WEB_RESOURCE_CONTEXT_ALL);
            // 过滤 project.root 资源到本地拦截器 (用于支持跨域访问)
            m_webView->AddWebResourceRequestedFilter(L"https://project.root/*", COREWEBVIEW2_WEB_RESOURCE_CONTEXT_ALL);

            m_webView->add_WebResourceRequested(
                Microsoft::WRL::Make<SimpleCallback<
                ICoreWebView2WebResourceRequestedEventHandler,
                std::function<HRESULT(ICoreWebView2*, ICoreWebView2WebResourceRequestedEventArgs*)>>>(
                    [this](ICoreWebView2* sender, ICoreWebView2WebResourceRequestedEventArgs* args) -> HRESULT {
                        Microsoft::WRL::ComPtr<ICoreWebView2WebResourceRequest> req;
                        args->get_Request(&req);
                        if (!req) return S_OK;
                        LPWSTR uri = nullptr;
                        req->get_Uri(&uri);
                        if (!uri) return S_OK;
                        std::wstring wuri(uri);
                        CoTaskMemFree(uri);

                        // 处理 project.root 请求
                        const std::wstring projectPrefix = L"https://project.root/";
                        if (wuri.rfind(projectPrefix, 0) == 0) {
                            if (m_virtualHostPath.empty()) return S_OK;
                            
                            std::wstring rel = wuri.substr(projectPrefix.size());
                            if (rel.find(L"..") != std::wstring::npos) return S_OK;
                            std::replace(rel.begin(), rel.end(), L'/', L'\\');
                            
                            // 构建完整路径：m_virtualHostPath 已经是选中的根目录
                            // rel 是相对路径，例如 "deploy.py" 或 "src\main.cpp"
                            // 如果 m_virtualHostPath 结尾没有斜杠，rel 开头也没有，需要补
                            std::wstring fullPath = m_virtualHostPath;
                            if (!fullPath.empty() && fullPath.back() != L'\\') fullPath += L"\\";
                            fullPath += rel;

                            Microsoft::WRL::ComPtr<IStream> stream;
                            if (SUCCEEDED(SHCreateStreamOnFileEx(fullPath.c_str(), STGM_READ | STGM_SHARE_DENY_NONE, FILE_ATTRIBUTE_NORMAL, FALSE, nullptr, &stream))) {
                                std::wstring ext;
                                size_t dot = rel.find_last_of(L'.');
                                if (dot != std::wstring::npos) ext = rel.substr(dot + 1);
                                std::wstring ct = L"application/octet-stream";
                                // 简单的 MIME 类型推断
                                if (ext == L"html") ct = L"text/html";
                                else if (ext == L"js") ct = L"text/javascript";
                                else if (ext == L"css") ct = L"text/css";
                                else if (ext == L"json") ct = L"application/json";
                                else if (ext == L"txt") ct = L"text/plain";
                                else if (ext == L"cpp" || ext == L"h" || ext == L"c") ct = L"text/plain";
                                
                                // 关键：添加 CORS 头
                                std::wstring headers = L"Content-Type: " + ct + L"\r\nAccess-Control-Allow-Origin: *\r\n";
                                Microsoft::WRL::ComPtr<ICoreWebView2WebResourceResponse> resp;
                                if (SUCCEEDED(m_webViewEnvironment->CreateWebResourceResponse(stream.Get(), 200, L"OK", headers.c_str(), &resp))) {
                                    args->put_Response(resp.Get());
                                }
                            }
                            return S_OK;
                        }

                        // 处理 appassets 请求 (原有逻辑)
                        const std::wstring prefix = L"https://appassets/";
                        if (wuri.rfind(prefix, 0) != 0) return S_OK;
                        std::wstring rel = wuri.substr(prefix.size());
                        if (rel.find(L"..") != std::wstring::npos) return S_OK;
                        std::replace(rel.begin(), rel.end(), L'/', L'\\');
                        std::wstring full = m_assetsFolder + L"\\" + rel;
                        Microsoft::WRL::ComPtr<IStream> stream;
                        if (SUCCEEDED(SHCreateStreamOnFileEx(full.c_str(), STGM_READ | STGM_SHARE_DENY_NONE, FILE_ATTRIBUTE_NORMAL, FALSE, nullptr, &stream))) {
                            std::wstring ext;
                            size_t dot = rel.find_last_of(L'.');
                            if (dot != std::wstring::npos) ext = rel.substr(dot + 1);
                            std::wstring ct = L"application/octet-stream";
                            if (ext == L"html") ct = L"text/html";
                            else if (ext == L"js") ct = L"text/javascript";
                            else if (ext == L"css") ct = L"text/css";
                            else if (ext == L"mp4") ct = L"video/mp4";
                            else if (ext == L"png") ct = L"image/png";
                            else if (ext == L"jpg" || ext == L"jpeg") ct = L"image/jpeg";
                            std::wstring headers = L"Content-Type: " + ct + L"\r\nAccess-Control-Allow-Origin: *\r\n";
                            Microsoft::WRL::ComPtr<ICoreWebView2WebResourceResponse> resp;
                            if (SUCCEEDED(m_webViewEnvironment->CreateWebResourceResponse(stream.Get(), 200, L"OK", headers.c_str(), &resp))) {
                                args->put_Response(resp.Get());
                            }
                        }
                        return S_OK;
                    }).Get(), nullptr);

            if (m_initializedCallback) {
                m_initializedCallback();
            }

            return S_OK;
        }

        // 处理来自JavaScript的消息
        void HandleWebMessage(const std::wstring& message) {
            if (m_dataReceivedCallback) {
                m_dataReceivedCallback(message);
            }
            if (message == L"ready") {
            }
            try {
                std::string s = Colo::RWwstring_to_utf8(message);
                auto j = nlohmann::json::parse(s);
                if (j.is_object() && j.contains("name") && j["name"].is_string()) {
                    std::wstring name = Colo::RWUTF8ToWString(j["name"].get<std::string>());
                    auto it = m_scriptCallbacks.find(name);
                    if (it != m_scriptCallbacks.end()) {
                        std::wstring dataParam;
                        if (j.contains("data")) {
                            if (j["data"].is_string()) dataParam = Colo::RWUTF8ToWString(j["data"].get<std::string>());
                            else dataParam = Colo::RWUTF8ToWString(j["data"].dump());
                        }
                        it->second(dataParam);
                        return;
                    }
                }
            } catch (...) {}
        }

        // 设置透明背景
        void SetTransparentBackground(bool transparent, const D2D1_COLOR_F& color = D2D1::ColorF(0, 0, 0, 0)) {
            m_transparentBackground = transparent;
            m_backgroundColor = color;
            UpdateTransparency();
        }

        // 设置背景颜色
        void SetBackgroundColor(const D2D1_COLOR_F& color) {
            m_backgroundColor = color;
            UpdateTransparency();
        }

        // 设置鼠标穿透
        void SetMouseTransparent(bool transparent) {
            m_mouseTransparent = transparent;
            UpdateMouseTransparency();
        }

        // 是否鼠标穿透
        bool IsMouseTransparent() const {
            return m_mouseTransparent;
        }

        // 设置Z序
        void SetZOrder(HWND hWndInsertAfter) {
            if (m_webViewController) {
                HWND hWndWebView = nullptr;
                m_webViewController->get_ParentWindow(&hWndWebView);
                if (hWndWebView) {
                    SetWindowPos(hWndWebView, hWndInsertAfter, 0, 0, 0, 0,
                        SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
                }
            }
        }

        // 加载HTML内容
        void LoadHtml(const std::wstring& htmlContent) {
            if (m_webView) {
                m_webView->NavigateToString(htmlContent.c_str());
            }
        }

        // 加载URL
        void LoadUrl(const std::wstring& url) {
            if (m_webView) {
                m_webView->Navigate(url.c_str());
            }
        }

        // 加载本地文件
        void LoadFile(const std::wstring& filePath) {
            if (m_webView) {
                std::wstring fileName = filePath;
                size_t pos = fileName.find_last_of(L"\\/");
                if (pos != std::wstring::npos) fileName = fileName.substr(pos + 1);
                std::wstring url = L"https://appassets/" + fileName;
                m_webView->Navigate(url.c_str());
            }
        }

        // 设置渲染区域
        void SetRect(const RECT& rect) {
            m_rect = rect;
            UpdateWebViewBounds();
        }

        // 获取渲染区域
        RECT GetRect() const {
            return m_rect;
        }

        // 显示/隐藏
        void SetVisible(bool visible) {
            m_isVisible = visible;
            if (m_webViewController) {
                m_webViewController->put_IsVisible(visible ? TRUE : FALSE);
            }
        }

        // 是否可见
        bool IsVisible() const {
            return m_isVisible;
        }

        // 是否初始化完成
        bool IsInitialized() const {
            return m_isInitialized;
        }

        // 执行JavaScript
        void ExecuteScript(const std::wstring& script,
            std::function<void(const std::wstring&)> callback = nullptr) {
            if (!m_webView) return;

            m_webView->ExecuteScript(
                script.c_str(),
                callback ?
                Microsoft::WRL::Make<SimpleCallback<
                ICoreWebView2ExecuteScriptCompletedHandler,
                std::function<HRESULT(HRESULT, LPCWSTR)>>>(
                    [callback](HRESULT errorCode, LPCWSTR result) -> HRESULT {
                        if (callback) {
                            callback(result ? result : L"");
                        }
                        return S_OK;
                    }).Get() : nullptr);
        }

        // 注册JavaScript回调
        void RegisterScriptCallback(const std::wstring& messageName,
            std::function<void(const std::wstring&)> callback) {
            m_scriptCallbacks[messageName] = callback;
        }

        // 注册数据接收回调
        void RegisterDataReceiver(std::function<void(const std::wstring&)> callback) {
            m_dataReceivedCallback = callback;
        }

        // 调用JavaScript函数
        void CallJavaScriptFunction(const std::wstring& functionName, const std::wstring& parameters = L"") {
            std::wstring script = functionName + L"(" + parameters + L");";
            ExecuteScript(script);
        }

        // 发送宽字符串数据到WebView
        void SendData(const std::wstring& data) {
            if (m_webView) {
                m_webView->PostWebMessageAsString(data.c_str());
            }
        }

        // 设置虚拟主机映射 (用于将本地文件夹映射为虚拟域名)
        // hostName: 虚拟域名 (例如 "project.root") - 在此实现中未使用，固定为 project.root
        // folderPath: 本地文件夹路径
        void SetVirtualHostMapping(const std::wstring& hostName, const std::wstring& folderPath) {
            m_virtualHostPath = folderPath;
            std::wcout << L"Mapping virtual host to: " << folderPath << std::endl;
        }

        // 设置初始化回调
        void SetInitializedCallback(std::function<void()> callback) {
            m_initializedCallback = callback;
            if (m_isInitialized && m_initializedCallback) {
                m_initializedCallback();
            }
        }

        // 启用虚拟鼠标
        void EnableVirtualMouse(bool enable) {
            m_virtualMouseEnabled = enable;
            if (enable && m_webView) {
                // 注入虚拟鼠标脚本
                std::wstring js = LR"(
                    (function() {
                        if (window.virtualMouseInitialized) return;
                        window.virtualMouseInitialized = true;

                        // 创建虚拟鼠标样式
                        const style = document.createElement('style');
                        style.textContent = `
                            #virtual-cursor {
                                position: fixed;
                                width: 20px;
                                height: 20px;
                                background-color: rgba(255, 0, 0, 0.5);
                                border: 2px solid white;
                                border-radius: 50%;
                                pointer-events: none;
                                z-index: 999999;
                                transform: translate(-50%, -50%);
                                transition: transform 0.05s ease;
                                box-shadow: 0 0 10px rgba(0,0,0,0.5);
                            }
                            #virtual-cursor.active {
                                background-color: rgba(255, 0, 0, 0.8);
                                transform: translate(-50%, -50%) scale(0.8);
                            }
                        `;
                        document.head.appendChild(style);

                        // 创建虚拟鼠标元素
                        const cursor = document.createElement('div');
                        cursor.id = 'virtual-cursor';
                        document.body.appendChild(cursor);

                        window.updateVirtualMouse = function(x, y, isDown, isClicked) {
                            cursor.style.left = x + 'px';
                            cursor.style.top = y + 'px';
                            
                            if (isDown) cursor.classList.add('active');
                            else cursor.classList.remove('active');

                            // 查找鼠标下的元素
                            const target = document.elementFromPoint(x, y);
                            if (target) {
                                // 模拟鼠标移动
                                target.dispatchEvent(new MouseEvent('mousemove', {
                                    bubbles: true, cancelable: true, view: window,
                                    clientX: x, clientY: y, buttons: isDown ? 1 : 0
                                }));

                                // 模拟点击
                                if (isClicked) {
                                    target.dispatchEvent(new MouseEvent('mousedown', {
                                        bubbles: true, cancelable: true, view: window,
                                        clientX: x, clientY: y, buttons: 1
                                    }));
                                    target.dispatchEvent(new MouseEvent('mouseup', {
                                        bubbles: true, cancelable: true, view: window,
                                        clientX: x, clientY: y, buttons: 1
                                    }));
                                    target.dispatchEvent(new MouseEvent('click', {
                                        bubbles: true, cancelable: true, view: window,
                                        clientX: x, clientY: y, buttons: 1
                                    }));
                                    
                                    // 尝试触发一些特定元素的点击 (如 a 标签)
                                    if (target.tagName === 'A' || target.tagName === 'BUTTON' || target.onclick) {
                                        // target.click(); // 有些时候原生 click() 比 dispatchEvent 更有效
                                    }
                                }
                            }
                        };
                    })();
                )";
                m_webView->ExecuteScript(js.c_str(), nullptr);
            }
        }

        // 更新虚拟鼠标状态
        void UpdateVirtualMouse() {
            if (!m_virtualMouseEnabled || !m_webView) return;

            POINT pt;
            GetCursorPos(&pt);

            // 1. 检查鼠标是否在窗口矩形内
            HWND hWndPoint = WindowFromPoint(pt);
            
            // 将屏幕坐标转换为客户端坐标
            POINT clientPt = pt;
            ScreenToClient(m_hWnd, &clientPt);

            // 检查是否在WebView区域内
            if (clientPt.x < m_rect.left || clientPt.x > m_rect.right ||
                clientPt.y < m_rect.top || clientPt.y > m_rect.bottom) {
                return;
            }

            // 2. 检查窗口是否被覆盖
            // 如果 WindowFromPoint 返回的不是当前窗口，也不是当前窗口的子窗口
            // 且如果是一个完全不相关的窗口（不是桌面，不是当前进程），则认为被覆盖
            if (hWndPoint != m_hWnd && !IsChild(m_hWnd, hWndPoint)) {
                // 进一步检查：如果是桌面窗口，我们仍然认为"未被覆盖"（因为我们在桌面上方）
                // 桌面窗口通常是 SysListView32, WorkerW 等
                WCHAR className[256];
                GetClassName(hWndPoint, className, 256);
                std::wstring cls(className);
                
                // 如果鼠标下是其他应用程序的窗口，则不处理
                if (cls != L"SysListView32" && cls != L"WorkerW" && cls != L"Progman" && cls != L"Shell_TrayWnd") {
                    // 如果鼠标下的窗口属于当前进程，也可以认为是安全的
                    DWORD pid;
                    GetWindowThreadProcessId(hWndPoint, &pid);
                    if (pid != GetCurrentProcessId()) {
                         return;
                    }
                }
            }

            // 获取鼠标状态
            bool isDown = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
            bool isClicked = isDown && !m_virtualMouseWasDown; // 按下的瞬间触发点击逻辑
            m_virtualMouseWasDown = isDown;

            // 发送更新指令到 JS
            // 为了性能，可以考虑只在变动时发送，但为了平滑移动，每帧发送也可以
            std::wstring script = L"if(window.updateVirtualMouse) window.updateVirtualMouse(" +
                std::to_wstring(clientPt.x) + L"," + std::to_wstring(clientPt.y) + L"," +
                (isDown ? L"true" : L"false") + L"," + (isClicked ? L"true" : L"false") + L");";

            m_webView->ExecuteScript(script.c_str(), nullptr);
        }

        // 渲染方法 - 与Otter2D渲染器兼容
        void Render(Otter::Graphics2D::Renderer& renderer) {
            if (!m_isVisible || !m_isInitialized) return;

            // 如果需要，可以在这里绘制WebView2的覆盖层
            // 例如绘制边框或调试信息
            if (m_renderer) {
                // 绘制WebView2区域的调试边框
                m_renderer->DrawRect(
                    static_cast<float>(m_rect.left),
                    static_cast<float>(m_rect.top),
                    static_cast<float>(m_rect.right - m_rect.left),
                    static_cast<float>(m_rect.bottom - m_rect.top),
                    D2D1::ColorF(1.0f, 0.0f, 0.0f, 0.5f),
                    2.0f
                );
            }
        }

        // 重写window.open
        void OverrideWindowOpen() {
            if (m_webView) {
                std::wstring script = L"window.open = function(url) {"
                    L"  if (url) window.location.href = url;"
                    L"  return window;"
                    L"};";

                m_webView->ExecuteScript(script.c_str(), nullptr);
            }
        }

        // 强制链接在当前窗口打开
        void ForceLinksToOpenInCurrentWindow() {
            if (m_webView) {
                std::wstring script = L"(function() {"
                    L"  function forceLinks() {"
                    L"    var links = document.getElementsByTagName('a');"
                    L"    for (var i = 0; i < links.length; i++) {"
                    L"      links[i].setAttribute('target', '_self');"
                    L"    }"
                    L"  }"
                    L"  forceLinks();"  // 立即执行一次
                    L"  new MutationObserver(forceLinks).observe("
                    L"    document.body, {childList: true, subtree: true}"
                    L"  );"  // 监控DOM变化并持续执行
                    L"})();";

                m_webView->ExecuteScript(script.c_str(), nullptr);
            }
        }

        // 添加CSS样式
        void AddCustomCSS(const std::wstring& css) {
            if (m_webView) {
                std::wstring script = L"(function() {"
                    L"  var style = document.createElement('style');"
                    L"  style.textContent = `" + css + L"`;"
                    L"  document.head.appendChild(style);"
                    L"})();";

                ExecuteScript(script);
            }
        }

        // 注入JavaScript文件
        void InjectJavaScript(const std::wstring& jsCode) {
            if (m_webView) {
                std::wstring script = L"(function() {" + jsCode + L"})();";
                ExecuteScript(script);
            }
        }

        // 前进导航
        void GoForward() {
            if (m_webView) {
                m_webView->GoForward();
            }
        }

        // 后退导航
        void GoBack() {
            if (m_webView) {
                m_webView->GoBack();
            }
        }

        // 重新加载
        void Reload() {
            if (m_webView) {
                m_webView->Reload();
            }
        }

        // 停止加载
        void Stop() {
            if (m_webView) {
                m_webView->Stop();
            }
        }

        // 获取当前URL
        std::wstring GetCurrentUrl() {
            if (!m_webView) return L"";

            LPWSTR url = nullptr;
            m_webView->get_Source(&url);
            if (url) {
                std::wstring result(url);
                CoTaskMemFree(url);
                return result;
            }
            return L"";
        }

        // 设置缩放级别 - 使用正确的接口方法
        void SetZoomFactor(double zoomFactor) {
            if (m_webViewController) {
                // 缩放因子是通过控制器设置的，不是WebView
                Microsoft::WRL::ComPtr<ICoreWebView2Controller2> controller2;
                if (SUCCEEDED(m_webViewController.As(&controller2))) {
                    controller2->put_ZoomFactor(zoomFactor);
                }
            }
        }

        // 获取缩放级别 - 使用正确的接口方法
        double GetZoomFactor() {
            if (!m_webViewController) return 1.0;

            double zoomFactor = 1.0;
            Microsoft::WRL::ComPtr<ICoreWebView2Controller2> controller2;
            if (SUCCEEDED(m_webViewController.As(&controller2))) {
                controller2->get_ZoomFactor(&zoomFactor);
            }
            return zoomFactor;
        }

        // 启用/禁用开发者工具
        void EnableDevTools(bool enable) {
            if (m_webView) {
                Microsoft::WRL::ComPtr<ICoreWebView2Settings> settings;
                m_webView->get_Settings(&settings);
                if (settings) {
                    settings->put_AreDevToolsEnabled(enable ? TRUE : FALSE);
                }
            }
        }

        // 启用/禁用上下文菜单
        void EnableContextMenu(bool enable) {
            if (m_webView) {
                Microsoft::WRL::ComPtr<ICoreWebView2Settings> settings;
                m_webView->get_Settings(&settings);
                if (settings) {
                    settings->put_AreDefaultContextMenusEnabled(enable ? TRUE : FALSE);
                }
            }
        }

        // 与D2D渲染器同步透明
        void SyncWithD2DRenderer(bool sync) {
            if (sync && m_renderer) {
                // 设置与D2D渲染器相同的透明背景
                SetTransparentBackground(true, D2D1::ColorF(0, 0, 0, 0));
            }
        }

        // 处理窗口消息
        bool HandleWindowMessage(UINT message, WPARAM wParam, LPARAM lParam) {
            // 可以在这里处理特定的窗口消息
            // 例如：调整大小、DPI变化等
            switch (message) {
            case WM_SIZE:
                // 窗口大小改变时更新WebView2边界
                UpdateWebViewBounds();
                return true;
            case WM_DPICHANGED:
                // DPI改变时处理
                return true;
            }
            return false;
        }

        // 通知父窗口位置改变
        void NotifyParentWindowPositionChanged() {
            if (m_webViewController) {
                m_webViewController->NotifyParentWindowPositionChanged();
            }
        }

        // 获取WebView控制器
        ICoreWebView2Controller* GetWebViewController() const {
            return m_webViewController.Get();
        }

        // 获取WebView2实例（高级用途）
        ICoreWebView2* GetWebView() const {
            return m_webView.Get();
        }
    };

} // namespace OtterWindow
