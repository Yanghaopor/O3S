# OtterControlBase.h 开发手册

## 概述

OtterControlBase.h 是 Otter 框架的 WebView 控件基类插件，提供了基于 WebView2 的 HTML/JS/CSS 渲染和控制功能。它构建在 Otter.h 和 Otter2D.h 之上，支持数据绑定、HTML构建、CSS样式管理和JavaScript交互。

### 插件依赖关系

- **核心依赖**: Otter.h (必须)
- **图形依赖**: Otter2D.h (必须)
- **WebView依赖**: OtterWebView2Renderer.h (必须)
- **功能扩展**: 可与其他插件配合使用

### 环境要求

- **开发环境**: Visual Studio 2022
- **C++标准**: C++17
- **NuGet包**: 
  - Microsoft.Web.WebView2
  - Microsoft.Windows.ImplementationLibrary  
  - WebView2.Runtime.X64

## 命名空间结构

OtterControlBase.h 在以下命名空间中定义：
```cpp
namespace OtterUI {
    // WebView控件实现
}
```

## 核心模板类

### DataBinding 数据绑定类

提供类型安全的数据绑定功能：

```cpp
template<typename T>
class DataBinding {
public:
    DataBinding(const T& initialValue = T{});
    
    void SetValue(const T& value);
    const T& GetValue() const;
    void SetUpdateCallback(std::function<void(const T&)> callback);
    operator T() const;
};
```

**使用说明**:
- `SetValue`: 设置数据值，如果值改变会触发回调
- `GetValue`: 获取当前数据值
- `SetUpdateCallback`: 设置数据更新时的回调函数
- 支持隐式类型转换到模板类型T

**实现原理**:
使用观察者模式实现数据绑定，当数据改变时自动通知所有注册的回调函数。

## 自定义数据结构

### FormData 表单数据结构

存储表单字段数据：
```cpp
struct FormData {
    std::map<std::wstring, std::wstring> fields;
    std::wstring ToJson() const;
    static FormData FromJson(const std::wstring& json);
};
```

### TableData 表格数据结构

存储表格数据：
```cpp
struct TableData {
    std::vector<std::vector<std::wstring>> rows;
    std::vector<std::wstring> headers;
    std::wstring ToJson() const;
    static TableData FromJson(const std::wstring& json);
};
```

### VideoData 视频数据结构

存储视频播放配置：
```cpp
struct VideoData {
    std::wstring url;
    bool autoplay = false;
    bool controls = true;
    bool loop = false;
    bool muted = false;
    std::wstring ToJson() const;
    static VideoData FromJson(const std::wstring& json);
};
```

## HTML构建器类

### HtmlBuilder HTML构建器

提供链式API构建HTML文档：

```cpp
class HtmlBuilder {
public:
    HtmlBuilder& operator+=(const std::wstring& content);
    
    // 文档结构
    HtmlBuilder& AddDoctype();
    HtmlBuilder& BeginHtml(const std::wstring& lang = L"en");
    HtmlBuilder& EndHtml();
    HtmlBuilder& BeginHead();
    HtmlBuilder& EndHead();
    HtmlBuilder& BeginBody(const std::wstring& style = L"");
    HtmlBuilder& EndBody();
    
    // 元信息
    HtmlBuilder& AddMeta(const std::wstring& charset = L"UTF-8");
    HtmlBuilder& AddTitle(const std::wstring& title);
    
    // 样式和脚本
    HtmlBuilder& AddStyle(const std::wstring& css);
    HtmlBuilder& AddScript(const std::wstring& javascript);
    
    // HTML元素
    HtmlBuilder& AddDiv(const std::wstring& content = L"", 
                       const std::wstring& id = L"",
                       const std::wstring& className = L"", 
                       const std::wstring& style = L"");
    
    HtmlBuilder& AddInput(const std::wstring& type, 
                        const std::wstring& id = L"",
                        const std::wstring& value = L"", 
                        const std::wstring& placeholder = L"");
    
    HtmlBuilder& AddTextarea(const std::wstring& id = L"", 
                           const std::wstring& value = L"",
                           const std::wstring& placeholder = L"", 
                           int rows = 3, int cols = 50);
    
    HtmlBuilder& AddButton(const std::wstring& text, 
                         const std::wstring& id = L"",
                         const std::wstring& onClick = L"");
    
    const std::wstring& GetHtml() const;
    void Clear();
};
```

**使用范例**:
```cpp
HtmlBuilder builder;
builder.AddDoctype()
    .BeginHtml()
    .BeginHead()
    .AddMeta()
    .AddTitle(L"My Page")
    .AddStyle(L"body { margin: 0; }")
    .EndHead()
    .BeginBody()
    .AddDiv(L"Hello World", L"content", L"container", L"color: red;")
    .AddButton(L"Click Me", L"myButton", L"alert('Hello')")
    .EndBody()
    .EndHtml();

std::wstring html = builder.GetHtml();
```

## CSS构建器类

### CssBuilder CSS构建器

提供链式API构建CSS样式：

```cpp
class CssBuilder {
public:
    CssBuilder& operator+=(const std::wstring& content);
    
    CssBuilder& AddRule(const std::wstring& selector, 
                       const std::wstring& properties);
    CssBuilder& AddClass(const std::wstring& className, 
                        const std::wstring& properties);
    CssBuilder& AddId(const std::wstring& id, 
                     const std::wstring& properties);
    CssBuilder& AddElement(const std::wstring& element, 
                         const std::wstring& properties);
    
    const std::wstring& GetCss() const;
    void Clear();
};
```

**使用范例**:
```cpp
CssBuilder css;
css.AddClass(L"container", L"width: 100%; height: 100%;")
   .AddId(L"myButton", L"background: blue; color: white;")
   .AddElement(L"body", L"margin: 0; padding: 0;");
```

## JavaScript构建器类

### JsBuilder JavaScript构建器

提供链式API构建JavaScript代码：

```cpp
class JsBuilder {
public:
    JsBuilder& operator+=(const std::wstring& content);
    
    JsBuilder& AddFunction(const std::wstring& name, 
                         const std::wstring& parameters,
                         const std::wstring& body);
    JsBuilder& AddEventListener(const std::wstring& elementId, 
                              const std::wstring& event,
                              const std::wstring& handler);
    JsBuilder& AddVariable(const std::wstring& name, 
                         const std::wstring& value,
                         bool useConst = true);
    JsBuilder& AddPostMessage(const std::wstring& data);
    
    const std::wstring& GetJs() const;
    void Clear();
};
```

**使用范例**:
```cpp
JsBuilder js;
js.AddVariable(L"appData", L"{ value: 42 }", true)
   .AddFunction(L"handleClick", L"event", L"console.log('Clicked');")
   .AddEventListener(L"myButton", L"click", L"handleClick")
   .AddPostMessage(L"JSON.stringify({type: 'update', data: appData})");
```

## 子窗口配置结构

### ChildWindowConfig 子窗口配置

配置WebView控件的窗口属性：

```cpp
struct ChildWindowConfig {
    bool show = true;                    // 是否显示
    bool resizable = false;              // 是否可调整大小
    bool draggable = false;              // 是否可拖动
    bool stretchable = false;            // 是否可拉伸
    bool noTitleBar = false;             // 是否无标题栏
    DWORD style = WS_CHILD | WS_VISIBLE; // 窗口样式
    DWORD exStyle = 0;                   // 扩展样式
    std::wstring className = L"OtterWebViewControl"; // 窗口类名
    std::wstring title = L"WebView Control";         // 窗口标题
    int childId = 1000;                  // 子窗口ID
};
```

## WebView控件基类

### WebViewControlBase WebView控件基类

模板化的WebView控件基类，支持多种数据类型：

```cpp
template<typename T = std::wstring>
class WebViewControlBase {
protected:
    // 受保护的成员和方法
    
public:
    // 构造函数
    WebViewControlBase(Otter::OtterWindow* parentWindow, 
                      const RECT& rect,
                      Otter::Graphics2D::Renderer* renderer = nullptr);
    
    virtual ~WebViewControlBase();
    
    // 窗口创建和管理
    bool CreateChildWindow();
    void SetRect(const RECT& rect);
    RECT GetRect() const;
    void SetVisible(bool visible);
    bool IsVisible() const;
    
    // HTML内容管理
    HtmlBuilder& GetHtmlBuilder();
    CssBuilder& GetCssBuilder();
    JsBuilder& GetJsBuilder();
    void SetCustomHtml(const std::wstring& html);
    void ReloadHtml();
    
    // 数据绑定
    void SetData(const T& data);
    const T& GetData() const;
    void SetDataChangedCallback(std::function<void(const T&)> callback);
    
    // JavaScript执行
    void ExecuteScript(const std::wstring& script);
    
    // 窗口配置
    void SetWindowConfig(const ChildWindowConfig& config);
    ChildWindowConfig GetWindowConfig() const;
    void UpdateWindowStyle();
    
    // 状态检查
    bool IsInitialized() const;
    HWND GetWindowHandle() const;
    Otter::OtterWindow* GetParentWindow() const;
    
    // 渲染和消息处理
    virtual void Render();
    virtual bool HandleWindowMessage(UINT message, 
                                   WPARAM wParam, 
                                   LPARAM lParam);
    
protected:
    // 需要子类实现的纯虚函数
    virtual void HandleWebMessage(const std::wstring& message) = 0;
    virtual void SendDataToWebView(const T& data) = 0;
    
    // 可重写的虚函数
    virtual std::wstring GenerateCompleteHtml();
    virtual LRESULT HandleChildWindowMessage(UINT msg, 
                                            WPARAM wParam, 
                                            LPARAM lParam);
    virtual void InitializeWebViewHandlers();
    virtual void InitializeWebView();
    virtual void StartDragging();
    virtual void HandleDragging();
    virtual void StopDragging();
};
```

### 构造函数详解

```cpp
WebViewControlBase(Otter::OtterWindow* parentWindow, 
                  const RECT& rect,
                  Otter::Graphics2D::Renderer* renderer = nullptr);
```

**参数说明**:
- `parentWindow`: 父窗口指针，必须是有效的OtterWindow实例
- `rect`: 控件的位置和大小矩形
- `renderer`: 可选的渲染器指针，如果为nullptr会从父窗口获取

### CreateChildWindow 方法

创建子窗口并初始化WebView2渲染器：

```cpp
bool CreateChildWindow();
```

**返回值**: 成功返回true，失败返回false

**执行流程**:
1. 检查父窗口有效性
2. 通过OtterWindow创建子窗口
3. 设置子窗口消息回调
4. 创建WebView2渲染器
5. 设置透明背景
6. 初始化WebView2

### 数据处理方法

```cpp
void SetData(const T& data);
const T& GetData() const;
void SetDataChangedCallback(std::function<void(const T&)> callback);
```

**使用说明**:
- `SetData`: 设置控件数据，会自动发送到WebView
- `GetData`: 获取当前数据
- `SetDataChangedCallback`: 设置数据改变时的回调函数

### HTML构建方法

```cpp
HtmlBuilder& GetHtmlBuilder();
CssBuilder& GetCssBuilder();
JsBuilder& GetJsBuilder();
void SetCustomHtml(const std::wstring& html);
void ReloadHtml();
```

**使用说明**:
- 通过构建器逐步构建HTML内容
- 或者使用SetCustomHtml直接设置完整HTML
- ReloadHtml重新加载当前HTML内容

### JavaScript执行

```cpp
void ExecuteScript(const std::wstring& script);
```

**使用说明**:
- 在WebView中执行JavaScript代码
- 代码会在WebView的上下文中执行
- 支持调用页面中定义的函数

## 便捷类型定义

提供常用数据类型的便捷别名：

```cpp
using TextWebViewControl = WebViewControlBase<std::wstring>;
using IntWebViewControl = WebViewControlBase<int>;
using BoolWebViewControl = WebViewControlBase<bool>;
using FormWebViewControl = WebViewControlBase<FormData>;
using TableWebViewControl = WebViewControlBase<TableData>;
using VideoWebViewControl = WebViewControlBase<VideoData>;
```

## 实现原理

### WebView2集成原理

OtterControlBase.h 使用 Microsoft Edge WebView2 控件来渲染HTML内容：

1. **窗口创建**: 通过OtterWindow创建子窗口作为WebView容器
2. **渲染器初始化**: 使用OtterWebView2Renderer初始化WebView2
3. **消息处理**: 处理窗口消息和WebView消息
4. **数据通信**: 通过postMessage进行C++和JavaScript之间的数据交换

### 数据绑定机制

采用观察者模式实现数据绑定：

1. 数据改变时自动通知所有监听器
2. 支持双向数据绑定（C++ ↔ JavaScript）
3. 类型安全的模板实现

### HTML构建架构

使用构建器模式提供流畅的API：

1. **HtmlBuilder**: 构建HTML文档结构
2. **CssBuilder**: 构建CSS样式规则  
3. **JsBuilder**: 构建JavaScript代码
4. 支持链式调用，代码可读性好

## 使用范例

### 基本使用范例

```cpp
#include "OtterControlBase.h"

using namespace OtterUI;

// 创建文本WebView控件
void CreateTextWebView(Otter::OtterWindow* parentWindow) {
    RECT rect = { 100, 100, 400, 300 };
    TextWebViewControl textControl(parentWindow, rect);
    
    // 构建HTML内容
    textControl.GetHtmlBuilder()
        .AddDoctype()
        .BeginHtml()
        .BeginHead()
        .AddTitle(L"Text Control")
        .EndHead()
        .BeginBody()
        .AddDiv(L"Hello WebView2!", L"content", L"", 
               L"font-size: 24px; color: blue;")
        .EndBody()
        .EndHtml();
    
    // 设置数据
    textControl.SetData(L"Initial text data");
    
    // 创建窗口
    if (textControl.CreateChildWindow()) {
        std::cout << "WebView control created successfully!" << std::endl;
    }
}
```

### 表单处理范例

```cpp
// 创建表单WebView控件
void CreateFormWebView(Otter::OtterWindow* parentWindow) {
    RECT rect = { 50, 50, 500, 400 };
    FormWebViewControl formControl(parentWindow, rect);
    
    // 构建表单HTML
    formControl.GetHtmlBuilder()
        .AddDoctype()
        .BeginHtml()
        .BeginHead()
        .AddStyle(L".form { padding: 20px; } .form input { margin: 5px; }")
        .EndHead()
        .BeginBody()
        .AddDiv(L"", L"form", L"form", L"")
        .AddInput(L"text", L"name", L"", L"Enter your name")
        .AddInput(L"email", L"email", L"", L"Enter your email")
        .AddButton(L"Submit", L"submitBtn", L"submitForm()")
        .EndBody()
        .EndHtml();
    
    // 添加JavaScript处理
    formControl.GetJsBuilder()
        .AddFunction(L"submitForm", L"", 
                   L"const name = document.getElementById('name').value;"
                   L"const email = document.getElementById('email').value;"
                   L"window.chrome.webview.postMessage(JSON.stringify({"
                   L"  type: 'formSubmit', "
                   L"  data: { name: name, email: email }"
                   L"}));");
    
    // 设置数据改变回调
    formControl.SetDataChangedCallback([](const FormData& formData) {
        std::wcout << L"Form data changed: " << formData.ToJson() << std::endl;
    });
    
    formControl.CreateChildWindow();
}
```

### 自定义控件范例

```cpp
// 自定义图表WebView控件
class ChartWebViewControl : public WebViewControlBase<std::vector<float>> {
public:
    ChartWebViewControl(Otter::OtterWindow* parentWindow, const RECT& rect)
        : WebViewControlBase(parentWindow, rect) {}
    
protected:
    void HandleWebMessage(const std::wstring& message) override {
        // 处理来自WebView的消息
        if (message.find(L"chartClick") != std::wstring::npos) {
            std::wcout << L"Chart clicked: " << message << std::endl;
        }
    }
    
    void SendDataToWebView(const std::vector<float>& data) override {
        // 发送数据到WebView
        std::wstring jsonData = L"[";
        for (size_t i = 0; i < data.size(); ++i) {
            if (i > 0) jsonData += L",";
            jsonData += std::to_wstring(data[i]);
        }
        jsonData += L"]";
        
        std::wstring script = L"updateChart(" + jsonData + L");";
        ExecuteScript(script);
    }
    
    std::wstring GenerateCompleteHtml() override {
        // 生成包含图表库的HTML
        HtmlBuilder builder;
        builder.AddDoctype()
            .BeginHtml()
            .BeginHead()
            .AddTitle(L"Chart Control")
            .AddScript(L"https://cdn.jsdelivr.net/npm/chart.js")
            .EndHead()
            .BeginBody()
            .AddDiv(L"", L"chartContainer", L"", 
                   L"width: 100%; height: 100%;")
            .AddCanvas(L"myChart", L"chart", L"width: 100%; height: 100%;")
            .EndBody()
            .EndHtml();
        
        return builder.GetHtml();
    }
};
```

## 插件集成说明

### 依赖关系管理

OtterControlBase.h 需要以下插件：

1. **Otter.h**: 核心窗口管理功能
2. **Otter2D.h**: 图形渲染支持
3. **OtterWebView2Renderer.h**: WebView2渲染器实现

### 初始化顺序

```cpp
// 1. 初始化Otter核心
Otter::OtterWindow mainWindow;
mainWindow.Create(L"Main Window", 800, 600);

// 2. 初始化Otter2D渲染器
Otter::Graphics2D::Renderer renderer;
renderer.Initialize(mainWindow.GetHwnd());

// 3. 创建WebView控件
OtterUI::TextWebViewControl webView(&mainWindow, 
                                  {100, 100, 400, 300}, 
                                  &renderer);

// 4. 创建并显示
webView.CreateChildWindow();
```

## 性能优化建议

1. **HTML缓存**: 对静态HTML内容进行缓存
2. **批量操作**: 批量执行JavaScript代码
3. **资源复用**: 复用WebView实例而不是频繁创建销毁
4. **消息过滤**: 只处理必要的窗口消息
5. **内存管理**: 及时释放不再使用的资源

## 常见问题解答

### Q: WebView2初始化失败怎么办？
A: 检查WebView2运行时是否安装，或者使用WebView2的固定版本模式。

### Q: 如何调试JavaScript代码？
A: 使用Edge DevTools附加到WebView2进程进行调试。

### Q: 如何处理跨域请求？
A: 配置WebView2的WebResourceRequested事件处理跨域请求。

### Q: 如何优化HTML渲染性能？
A: 使用CSS硬件加速，避免复杂的CSS选择器，优化JavaScript执行。

## 版本兼容性

- 需要 WebView2 Runtime 1.0+
- 与 Otter.h 核心库完全兼容
- 需要 Otter2D.h 版本 1.0+
- 支持 C++17 标准特性

## 总结

OtterControlBase.h 提供了强大的WebView控件基础设施，支持丰富的HTML内容渲染、数据绑定和JavaScript交互。通过模板化的设计和构建器模式，可以轻松创建各种类型的WebView控件，从简单的文本显示到复杂的数据可视化图表。