# OtterWebView2Renderer.h 开发手册

## 概述

OtterWebView2Renderer.h 是 Otter 框架的 WebView2 渲染器插件，提供了基于 Microsoft Edge WebView2 的现代网页渲染能力。该组件允许在 Otter 应用程序中嵌入 Web 内容，支持透明背景、鼠标穿透、JavaScript 交互等高级特性。

## 环境要求

- **开发环境**: Visual Studio 2022
- **C++标准**: C++17
- **SDL检查**: 禁用
- **NuGet包依赖**:
  - Microsoft.Web.WebView2
  - Microsoft.Windows.ImplementationLibrary
  - WebView2.Runtime.X64

## 插件依赖关系

OtterWebView2Renderer.h 依赖于以下核心组件：
- **Otter.h**: 核心框架（必需）
- **Otter2D.h**: 2D 图形渲染支持（可选，用于透明背景同步）

## 命名空间

```cpp
namespace OtterWeb
```

## 核心组件

### SimpleCallback 模板类

#### 功能描述
简化 COM 回调接口的包装器，用于处理 WebView2 的各种异步回调。

#### 模板参数
- `Interface`: COM 接口类型（如 ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler）
- `F`: 函数对象类型（std::function 或 lambda）

#### 构造函数
```cpp
SimpleCallback(F&& func)
```
- `func`: 要包装的函数对象，使用完美转发保存

#### Invoke 方法重载

##### 环境创建回调
```cpp
HRESULT Invoke(HRESULT result, ICoreWebView2Environment* environment)
```
- `result`: 操作结果 HRESULT
- `environment`: 创建的 WebView2 环境对象
- **返回值**: 调用包装函数的返回值

##### 控制器创建回调
```cpp
HRESULT Invoke(HRESULT result, ICoreWebView2Controller* controller)
```
- `result`: 操作结果 HRESULT
- `controller`: 创建的 WebView2 控制器对象
- **返回值**: 调用包装函数的返回值

##### 脚本执行回调
```cpp
HRESULT Invoke(HRESULT errorCode, LPCWSTR resultObjectAsJson)
```
- `errorCode`: 脚本执行错误码
- `resultObjectAsJson`: 脚本执行结果的 JSON 字符串
- **返回值**: 调用包装函数的返回值

##### 新窗口请求回调
```cpp
HRESULT Invoke(ICoreWebView2* sender, ICoreWebView2NewWindowRequestedEventArgs* args)
```
- `sender`: 触发事件的 WebView2 实例
- `args`: 新窗口请求事件参数
- **返回值**: 调用包装函数的返回值

##### Web 消息接收回调
```cpp
HRESULT Invoke(ICoreWebView2* sender, ICoreWebView2WebMessageReceivedEventArgs* args)
```
- `sender`: 触发事件的 WebView2 实例
- `args`: Web 消息接收事件参数
- **返回值**: 调用包装函数的返回值

#### 实现原理
SimpleCallback 使用 Microsoft::WRL::RuntimeClass 创建 COM 对象，将 C++ std::function 包装成 COM 接口。这种设计避免了手动实现 COM 接口的复杂性，简化了异步回调的处理。

### OtterWebView2Renderer 类

#### 功能描述
主要的 WebView2 渲染器类，负责管理 WebView2 环境、控制器和 Web 内容的渲染。

#### 私有成员变量

##### 窗口和区域控制
- `HWND m_hWnd`: 父窗口句柄
- `RECT m_rect`: WebView2 渲染区域
- `bool m_isVisible`: 可见性状态

##### WebView2 核心对象
- `ComPtr<ICoreWebView2> m_webView`: WebView2 实例
- `ComPtr<ICoreWebView2Controller> m_webViewController`: WebView2 控制器
- `ComPtr<ICoreWebView2Environment> m_webViewEnvironment`: WebView2 环境
- `bool m_isInitialized`: 初始化状态

##### 视觉效果控制
- `bool m_transparentBackground`: 透明背景启用状态
- `D2D1_COLOR_F m_backgroundColor`: 背景颜色
- `bool m_mouseTransparent`: 鼠标穿透启用状态

##### 渲染器引用
- `Otter::Graphics2D::Renderer* m_renderer`: 可选的 2D 渲染器引用

##### 回调系统
- `std::function<void()> m_initializedCallback`: 初始化完成回调
- `std::map<std::wstring, std::function<void(const std::wstring&)>> m_scriptCallbacks`: JavaScript 回调映射

#### 构造函数

```cpp
OtterWebView2Renderer(HWND hWnd, const RECT& rect, Otter::Graphics2D::Renderer* renderer = nullptr)
```

##### 参数说明
- `hWnd`: 父窗口句柄，WebView2 将创建在此窗口内
- `rect`: 初始渲染区域，定义 WebView2 的位置和大小
- `renderer`: 可选的 2D 渲染器指针，用于透明背景同步和调试绘制

##### 使用范例
```cpp
// 创建 WebView2 渲染器
RECT webRect = { 100, 100, 800, 600 };
OtterWeb::OtterWebView2Renderer webView(hWnd, webRect, &renderer);
```

#### 析构函数
```cpp
~OtterWebView2Renderer()
```
自动关闭 WebView2 控制器，释放 COM 资源。

#### 初始化方法

##### Initialize()
```cpp
bool Initialize()
```
初始化 WebView2 环境，创建用户数据文件夹，启动环境创建过程。

**返回值**: 
- `true`: 初始化请求成功发送
- `false`: 初始化失败

**实现细节**:
1. 创建用户数据文件夹（WebView2Data）
2. 调用 CreateCoreWebView2EnvironmentWithOptions
3. 设置环境创建回调

##### OnEnvironmentCreated()
```cpp
HRESULT OnEnvironmentCreated(HRESULT result, ICoreWebView2Environment* env)
```
环境创建完成回调，处理创建结果并启动控制器创建。

##### OnControllerCreated()
```cpp
HRESULT OnControllerCreated(HRESULT result, ICoreWebView2Controller* controller)
```
控制器创建完成回调，配置 WebView2 设置和事件处理。

#### 区域和位置控制

##### UpdateWebViewBounds()
```cpp
void UpdateWebViewBounds()
```
更新 WebView2 控件的位置和大小，确保与 m_rect 同步。

##### SetRect()
```cpp
void SetRect(const RECT& rect)
```
设置新的渲染区域并更新边界。
- `rect`: 新的矩形区域

##### GetRect()
```cpp
RECT GetRect() const
```
获取当前渲染区域。

##### NotifyParentWindowPositionChanged()
```cpp
void NotifyParentWindowPositionChanged()
```
通知 WebView2 父窗口位置已发生改变。
**用途**: 在无边框窗口拖动时调用此方法，可强制 WebView2 重新计算其相对于屏幕的位置，解决拖动过程中的画面滞后或“瞬移”问题。
**使用建议**: 在主窗口的 `WM_MOVE` 消息处理或 `WindowCallback` 的 `moved` 事件中调用。

#### 视觉效果控制

##### SetTransparentBackground()
```cpp
void SetTransparentBackground(bool transparent, const D2D1_COLOR_F& color = D2D1::ColorF(0, 0, 0, 0))
```
设置透明背景状态和颜色。
- `transparent`: 是否启用透明背景
- `color`: 背景颜色（默认透明黑色）

##### SetBackgroundColor()
```cpp
void SetBackgroundColor(const D2D1_COLOR_F& color)
```
设置背景颜色。
- `color`: 新的背景颜色

##### UpdateTransparency()
```cpp
void UpdateTransparency()
```
更新透明背景设置，应用颜色到 WebView2 控件。

##### SetMouseTransparent()
```cpp
void SetMouseTransparent(bool transparent)
```
设置鼠标穿透状态。
- `transparent`: 是否启用鼠标穿透

##### IsMouseTransparent()
```cpp
bool IsMouseTransparent() const
```
获取鼠标穿透状态。

##### UpdateMouseTransparency()
```cpp
void UpdateMouseTransparency()
```
更新鼠标穿透状态，修改窗口扩展样式。

#### 可见性控制

##### SetVisible()
```cpp
void SetVisible(bool visible)
```
设置可见性状态。
- `visible`: 是否可见

##### IsVisible()
```cpp
bool IsVisible() const
```
获取可见性状态。

##### IsInitialized()
```cpp
bool IsInitialized() const
```
获取初始化完成状态。

#### 内容加载方法

##### LoadHtml()
```cpp
void LoadHtml(const std::wstring& htmlContent)
```
加载 HTML 字符串内容。
- `htmlContent`: HTML 内容字符串

##### LoadUrl()
```cpp
void LoadUrl(const std::wstring& url)
```
加载 URL 地址。
- `url`: 要加载的 URL

##### LoadFile()
```cpp
void LoadFile(const std::wstring& filePath)
```
加载本地文件（通过 `https://appassets/` 映射）。
- `filePath`: 本地文件路径（将文件名映射为 `https://appassets/<文件名>` 并由本地资源拦截器加载）

### 本地文件映射 (appassets)

为了简化本地资源的访问，`OtterWebView2Renderer` 实现了一个强大的本地文件映射功能。它会自动拦截所有发往 `https://appassets/*` 的网络请求，并将它们重定向到您项目中的 `Page` 文件夹。

#### 工作原理

1.  **拦截请求**: WebView2 会捕获所有以 `https://appassets/` 开头的 URL 请求。
2.  **解析路径**: 渲染器会提取 URL 中 `https://appassets/` 之后的部分作为相对文件路径。
3.  **定位文件**: 它会在项目的 `Page` 目录中查找这个相对路径对应的文件。为了增加灵活性，它会向上搜索两级父目录来寻找 `Page` 文件夹。
4.  **返回文件内容**: 找到文件后，渲染器会读取文件内容，并根据文件扩展名（如 `.html`, `.css`, `.js`, `.png`）设置正确的 MIME 类型，然后将内容返回给 WebView2 进行渲染。

#### 使用范例

假设您的 `Page` 目录结构如下：

```
/Page
  - index.html
  - /css
    - style.css
  - /images
    - logo.png
```

您可以在 `index.html` 中像下面这样引用这些本地资源，而无需关心复杂的相对或绝对路径：

```html
<!DOCTYPE html>
<html>
<head>
    <title>My App</title>
    <!-- 引用本地CSS文件 -->
    <link rel="stylesheet" href="https://appassets/css/style.css">
</head>
<body>
    <h1>Welcome!</h1>
    <!-- 引用本地图片 -->
    <img src="https://appassets/images/logo.png" alt="Logo">
</body>
</html>
```

这个功能极大地简化了将 Web 前端资源与 C++ 后端打包的过程，让您可以像开发普通网站一样组织和引用您的本地文件。

### 虚拟主机映射 (project.root)

为便捷访问项目根目录下的任意文件，渲染器支持将本地文件夹映射为虚拟域名 `https://project.root/`，并自动添加 CORS 头以便前端正常访问。

#### 映射 API

```cpp
void SetVirtualHostMapping(const std::wstring& hostName, const std::wstring& folderPath)
```

- `hostName`: 虚拟域名（当前实现固定支持 `project.root`）
- `folderPath`: 要映射的本地文件夹路径（例如项目根目录）

调用后，访问 `https://project.root/<相对路径>` 的请求会被重定向到 `folderPath` 下的对应文件，并返回正确的 MIME 类型与 `Access-Control-Allow-Origin: *` 响应头。

#### 使用范例

```cpp
// 选择并映射项目根目录（示例中假设您已有一个有效的路径变量）
std::wstring projectRoot = SelectProjectRootPath();
webview->SetVirtualHostMapping(L"project.root", projectRoot);

// 之后在前端可直接请求项目文件
```

```html
<!-- 通过虚拟主机引用项目中的脚本或资源 -->
<script src="https://project.root/deploy.js"></script>
<img src="https://project.root/assets/logo.png">

<script>
  // 也可使用 fetch 读取任意文本/JSON
  fetch('https://project.root/src/main.cpp')
    .then(r => r.text())
    .then(console.log);
</script>
```

实现位置参考：资源过滤与响应创建在 `OtterCreatAlpha3/OtterWebView2Renderer.h:287-373`，请求拦截包含 `https://project.root/*` 与 `https://appassets/*` 并注入 `Access-Control-Allow-Origin: *` 头。

### 多窗口与域名不冲突

为支持在多个窗口中为不同文件夹提供“本地服务器”，同时使用相同或不同的域名而互不冲突，拦截与映射设计遵循“窗口级作用域”的原则：

- 作用域隔离
  - 每个 `OtterWebView2Renderer` 实例在其私有 `WebView2` 上分别注册过滤器与事件处理器：
    - 过滤器注册：`OtterCreatAlpha3/OtterWebView2Renderer.h:288-291` 通过 `AddWebResourceRequestedFilter` 注册在“当前 WebView 实例”上
    - 请求拦截：`OtterCreatAlpha3/OtterWebView2Renderer.h:292-373` 通过 `add_WebResourceRequested` 仅拦截“该实例内发起”的请求
  - 因为过滤与拦截均绑定到具体 WebView 实例，任意两个窗口即使访问相同域名（如 `https://project.root`），也会分别由各自的拦截器处理，不存在跨窗口共享与冲突

- 路径解析与本地根目录
  - 当前窗口的本地根目录通过成员变量 `m_virtualHostPath` 保存（设定接口：`OtterCreatAlpha3/OtterWebView2Renderer.h:535-538`）
  - 请求命中 `https://project.root/*` 时，拦截器将 `/*` 之后的相对路径解析为本地文件路径：`OtterCreatAlpha3/OtterWebView2Renderer.h:309-321`
  - 不同窗口各自维护不同的 `m_virtualHostPath`，因此同一 URL 在不同窗口解析到不同的本地文件夹，达到“同域名、不同内容”的窗口隔离效果

- 响应构造与实例绑定
  - 响应由当前实例持有的环境对象创建：`m_webViewEnvironment->CreateWebResourceResponse(...)`（`OtterCreatAlpha3/OtterWebView2Renderer.h:339`）
  - 创建出的响应仅通过当前窗口的事件参数 `args->put_Response(resp)` 返回给本窗口（`OtterCreatAlpha3/OtterWebView2Renderer.h:340-341`），不会影响其他窗口

- 与 appassets 并存且不冲突
  - 同一窗口还可同时拦截 `https://appassets/*`（`OtterCreatAlpha3/OtterWebView2Renderer.h:346-371`），其本地根目录 `m_assetsFolder` 在环境创建时计算（`OtterCreatAlpha3/OtterWebView2Renderer.h:103-109`）
  - 两种映射在同一窗口内并存，且每个窗口各自独立，不产生交叉影响

#### 多窗口示例（不同文件夹）

```cpp
// 创建两个窗口的 WebView 渲染器（伪代码：路径建议通过选择器或配置获取）
OtterWeb::OtterWebView2Renderer viewA(hWndA, rectA);
OtterWeb::OtterWebView2Renderer viewB(hWndB, rectB);

std::wstring rootA = GetProjectRootPathA();
std::wstring rootB = GetProjectRootPathB();

// 映射到相同域名，但根目录不同
viewA.SetVirtualHostMapping(L"project.root", rootA);
viewB.SetVirtualHostMapping(L"project.root", rootB);

// 两个窗口分别访问同一 URL，将得到各自本地目录下的内容
// 前端：fetch('https://project.root/index.html')
```

#### 设计选择说明

- 采用“窗口级拦截”而非全局主机映射，避免不同窗口之间的资源解析互相污染
- 保持域名（如 `project.root`）不变即可实现隔离；如果需要进一步区分域名，也可在未来扩展为根据 `hostName` 注册对应过滤器（当前实现固定匹配 `project.root`，但不影响多窗口隔离）

#### JavaScript 交互

##### ExecuteScript()
```cpp
void ExecuteScript(const std::wstring& script, std::function<void(const std::wstring&)> callback = nullptr)
```
执行 JavaScript 代码。
- `script`: JavaScript 代码字符串
- `callback`: 执行完成回调函数（可选）

##### RegisterScriptCallback()
```cpp
void RegisterScriptCallback(const std::wstring& messageName, std::function<void(const std::wstring&)> callback)
```
注册 JavaScript 消息回调。
- `messageName`: 消息名称
- `callback`: 消息处理回调函数

##### RegisterDataReceiver()
```cpp
void RegisterDataReceiver(std::function<void(const std::wstring&)> callback)
```
注册一个全局数据接收器，用于处理从 WebView 发送过来的所有 Web 消息。

- `callback`: 一个 `std::function<void(const std::wstring&)>` 类型的回调函数，当接收到消息时将被调用。

**实现细节**:
- **全局捕获**: 与 `RegisterScriptCallback` 不同，此函数注册的回调会捕获所有通过 `window.chrome.webview.postMessage` 发送的消息，无论消息内容是什么。
- **单一回调**: 同一时间只能注册一个数据接收器。后续的调用会覆盖之前的回调。

**使用范例**:

**C++ 端**
```cpp
// 注册一个回调来处理从 JavaScript 收到的数据
webview->RegisterDataReceiver([&](const std::wstring& data) {
    // 在控制台打印收到的数据
    std::wcout << L"从 WebView 收到数据: " << data << std::endl;
});
```

**JavaScript 端**
```html
<button id="sendButton">Send Data to C++</button>

<script>
    const sendButton = document.getElementById('sendButton');
    sendButton.addEventListener('click', () => {
        const message = 'Hello from JavaScript!';
        // 使用 postMessage 将数据发送到 C++ 后端
        window.chrome.webview.postMessage(message);
    });
</script>
```

此功能为实现从前端到后端的通用数据通信提供了基础。

##### CallJavaScriptFunction()
```cpp
void CallJavaScriptFunction(const std::wstring& functionName, const std::wstring& parameters = L"")
```
调用 JavaScript 函数。
- `functionName`: 函数名称
- `parameters`: 函数参数（字符串形式）

##### SendData()
```cpp
void SendData(const std::wstring& data)
```
向 WebView 发送字符串消息。内部使用 WebView2 的 `PostWebMessageAsString`，前端可通过 `window.chrome.webview` 接收。

- `data`: 要发送的字符串数据

**实现细节**:
- 直接将 `wstring` 转为 UTF-16 并发送；消息内容按原样传递给前端
- 前端接收事件：`window.chrome.webview.addEventListener('message', handler)`

**使用范例**:

**C++ 端 (`MAIN.cpp`)**
```cpp
// 在窗口的更新回调中周期性发送数据
MainWin->SetUpdateCallback([&](int TimeDate) {
    static int counter = 0;
    counter++;
    std::wstring dataToSend = L"来自 C++ 的计数器: " + std::to_wstring(counter);
    webview->SendData(dataToSend);
});
```

**JavaScript 端 (`MainWin.html`)**
```html
<div id="testLenValue"></div>

<script>
  const displayElement = document.getElementById('testLenValue');
  window.chrome.webview.addEventListener('message', (event) => {
    // 通过 event.data 获取 C++ 发送的消息
    if (displayElement) {
      displayElement.textContent = event.data;
    }
  });
</script>
```

提示：如果您希望直接调用某个前端函数，可改用 `CallJavaScriptFunction(functionName, parameters)`（详见下文接口说明）。

实现位置参考：`OtterCreatAlpha3/OtterWebView2Renderer.h:525-530` 使用 `PostWebMessageAsString` 发送消息。

##### HandleWebMessage()
```cpp
void HandleWebMessage(const std::wstring& message)
```
处理来自 JavaScript 的 Web 消息。
- `message`: 接收到的消息内容

#### 回调系统

##### SetInitializedCallback()
```cpp
void SetInitializedCallback(std::function<void()> callback)
```
设置初始化完成回调。
- `callback`: 初始化完成时调用的函数

#### 导航控制

##### GoForward()
```cpp
void GoForward()
```
前进导航。

##### GoBack()
```cpp
void GoBack()
```
后退导航。

##### Reload()
```cpp
void Reload()
```
重新加载当前页面。

##### Stop()
```cpp
void Stop()
```
停止加载。

##### GetCurrentUrl()
```cpp
std::wstring GetCurrentUrl()
```
获取当前页面 URL。

#### 视图控制

##### SetZOrder()
```cpp
void SetZOrder(HWND hWndInsertAfter)
```
设置 Z 序。
- `hWndInsertAfter`: 插入位置的窗口句柄

##### SetZoomFactor()
```cpp
void SetZoomFactor(double zoomFactor)
```
设置缩放级别。
- `zoomFactor`: 缩放因子（1.0 = 100%）

##### GetZoomFactor()
```cpp
double GetZoomFactor()
```
获取当前缩放级别。

#### 功能启用/禁用

##### EnableDevTools()
```cpp
void EnableDevTools(bool enable)
```
启用/禁用开发者工具。
- `enable`: 是否启用

##### EnableContextMenu()
```cpp
void EnableContextMenu(bool enable)
```
启用/禁用上下文菜单。
- `enable`: 是否启用

#### 高级功能

##### OverrideWindowOpen()
```cpp
void OverrideWindowOpen()
```
重写 window.open 函数，强制在当前窗口打开。

##### ForceLinksToOpenInCurrentWindow()
```cpp
void ForceLinksToOpenInCurrentWindow()
```
强制所有链接在当前窗口打开。

##### AddCustomCSS()
```cpp
void AddCustomCSS(const std::wstring& css)
```
添加自定义 CSS 样式。
- `css`: CSS 样式字符串

##### InjectJavaScript()
```cpp
void InjectJavaScript(const std::wstring& jsCode)
```
注入 JavaScript 代码。
- `jsCode`: JavaScript 代码

##### SyncWithD2DRenderer()
```cpp
void SyncWithD2DRenderer(bool sync)
```
与 D2D 渲染器同步透明设置。
- `sync`: 是否同步

#### 虚拟鼠标系统 (Virtual Mouse)

当窗口设置为全透明穿透（例如使用 `EnableBorderlessGlass` 配合 `HTTRANSPARENT`）时，系统鼠标事件会直接穿透窗口到达下层应用。为了在此模式下仍能与 Web 内容交互，Otter 提供了虚拟鼠标系统。

##### EnableVirtualMouse()
```cpp
void EnableVirtualMouse(bool enable)
```
启用或禁用虚拟鼠标功能。
- `enable`: `true` 启用，`false` 禁用。
**原理**: 向页面注入 JavaScript 代码，创建一个跟随系统鼠标的虚拟光标 DOM 元素，并模拟点击、悬停等事件。

##### UpdateVirtualMouse()
```cpp
void UpdateVirtualMouse()
```
更新虚拟鼠标的状态。
**必须调用**: 需要在主窗口的 `UpdateCallback` 循环中持续调用此方法。
**功能**: 
1. 获取全局鼠标坐标。
2. 检测鼠标是否在窗口区域内。
3. 检测窗口是否被其他应用遮挡（使用 `WindowFromPoint`）。
4. 将坐标和状态同步给 Web 页面中的虚拟光标。

**完整使用范例**:

```cpp
// 1. 在 WebView 初始化时启用
webview.SetInitializedCallback([&webview]() {
    webview.EnableVirtualMouse(true);
});

// 2. 在窗口更新循环中驱动
WindowS->SetUpdateCallback([&webview](double deltaTime) {
    webview.UpdateVirtualMouse();
});
```

#### 消息处理

##### HandleWindowMessage()
```cpp
bool HandleWindowMessage(UINT message, WPARAM wParam, LPARAM lParam)
```
处理窗口消息。
- `message`: 消息类型
- `wParam`: 消息参数
- `lParam`: 消息参数
- **返回值**: 是否处理了该消息

支持的消息类型：
- `WM_SIZE`: 窗口大小改变
- `WM_DPICHANGED`: DPI 改变

#### 高级访问

##### GetWebViewController()
```cpp
ICoreWebView2Controller* GetWebViewController() const
```
获取 WebView2 控制器（高级用途）。

##### GetWebView()
```cpp
ICoreWebView2* GetWebView() const
```
获取 WebView2 实例（高级用途）。

#### 渲染方法

##### Render()
```cpp
void Render(Otter::Graphics2D::Renderer& renderer)
```
渲染方法，与 Otter2D 渲染器兼容。
- `renderer`: 2D 渲染器引用

**功能**: 在调试模式下绘制 WebView2 区域的边框

## 实现原理详解

### WebView2 集成架构

OtterWebView2Renderer 采用分层架构：

1. **环境层**: 管理 WebView2 运行时环境
2. **控制器层**: 控制 WebView2 实例的创建和销毁
3. **视图层**: 处理渲染和用户交互
4. **回调层**: 处理异步操作和事件

### 透明背景实现

透明背景通过以下机制实现：
1. 设置 WebView2 的默认背景颜色为透明
2. 使用 ICoreWebView2Controller2 接口的 put_DefaultBackgroundColor 方法
3. 支持 RGBA 颜色格式，alpha 通道控制透明度

### 鼠标穿透机制

鼠标穿透通过修改窗口扩展样式实现：
1. 获取 WebView2 控件的父窗口句柄
2. 修改 GWL_EXSTYLE 样式，添加或移除 WS_EX_TRANSPARENT
3. 使用 SetWindowPos 强制样式更新

### 异步回调处理

使用 SimpleCallback 模板简化 COM 回调：
1. 将 std::function 包装成 COM 接口
2. 支持多种回调接口类型
3. 自动处理引用计数和生命周期管理

### JavaScript 交互系统

双向 JavaScript 通信支持：
1. **C++ → JavaScript**: 通过 ExecuteScript 和 CallJavaScriptFunction
2. **JavaScript → C++**: 通过 Web 消息接收和回调映射
3. **消息路由**: 基于消息名称的路由机制

## 使用范例

### 基本使用

```cpp
#include "OtterWebView2Renderer.h"

// 创建 WebView2 渲染器
RECT rect = { 0, 0, 800, 600 };
OtterWeb::OtterWebView2Renderer webView(hWnd, rect);

// 等待初始化完成
webView.SetInitializedCallback([]() {
    std::wcout << L"WebView2 初始化完成" << std::endl;
    
    // 加载网页
    webView.LoadUrl(L"https://example.com");
});

// 启用透明背景
webView.SetTransparentBackground(true);

// 在消息循环中处理窗口消息
webView.HandleWindowMessage(message, wParam, lParam);
```

### 高级交互示例

```cpp
// 注册 JavaScript 回调
webView.RegisterScriptCallback(L"buttonClicked", [](const std::wstring& data) {
    std::wcout << L"按钮被点击: " << data << std::endl;
});

// 执行 JavaScript
webView.ExecuteScript(L"document.title = 'Hello WebView2'");

// 调用 JavaScript 函数
webView.CallJavaScriptFunction(L"showMessage", L"'Hello from C++'");

// 添加自定义样式
webView.AddCustomCSS(L"body { background: transparent; }");

// 注入自定义 JavaScript
webView.InjectJavaScript(L"console.log('Injected script executed');");
```

### 与 Otter2D 集成

```cpp
#include "Otter2D.h"
#include "OtterWebView2Renderer.h"

// 创建 2D 渲染器和 WebView2 渲染器
Otter::Graphics2D::Renderer renderer(hWnd);
RECT webRect = { 100, 100, 700, 500 };
OtterWeb::OtterWebView2Renderer webView(hWnd, webRect, &renderer);

// 同步透明设置
webView.SyncWithD2DRenderer(true);

// 在渲染循环中
void Render() {
    renderer.BeginDraw();
    
    // 绘制 2D 内容
    renderer.DrawText(L"Hello Otter2D", 50, 50, D2D1::ColorF::White);
    
    // 渲染 WebView2（绘制调试边框）
    webView.Render(renderer);
    
    renderer.EndDraw();
}
```

## 最佳实践

### 初始化顺序
1. 先创建 OtterWebView2Renderer 实例
2. 设置初始化回调
3. 在回调中执行加载操作

### 资源管理
1. WebView2Renderer 析构时会自动释放资源
2. 避免在析构后访问 WebView2 对象
3. 使用 ComPtr 自动管理 COM 对象生命周期

### 性能优化
1. 批量执行 JavaScript 操作
2. 使用异步回调处理长时间操作
3. 合理设置渲染区域大小

### 错误处理
1. 检查 Initialize() 返回值
2. 处理异步回调中的错误结果
3. 使用 OutputDebugString 输出调试信息

## 常见问题解答

### Q: WebView2 环境创建失败怎么办？
A: 检查 NuGet 包是否正确安装，确保 WebView2 运行时已安装。

### Q: 透明背景不生效怎么办？
A: 确保使用了 ICoreWebView2Controller2 接口，并正确设置颜色值。

### Q: JavaScript 执行失败怎么办？
A: 检查脚本语法，使用开发者工具调试。

### Q: 如何处理跨域问题？
A: 配置 WebView2 环境选项设置跨域权限。

## 插件依赖说明

OtterWebView2Renderer.h 是 OtterControlBase.h 的核心依赖组件，为 WebView 控件提供实际的渲染能力。在使用 OtterControlBase 的 WebView 相关功能前，必须确保 OtterWebView2Renderer.h 已正确集成。

## 版本兼容性

- 支持 WebView2 稳定版和预览版
- 兼容 Windows 10 及以上版本
- 需要 Edge Chromium 浏览器支持

---

*本文档根据 OtterWebView2Renderer.h 文件内容生成，涵盖了所有公开接口和实现细节。*
