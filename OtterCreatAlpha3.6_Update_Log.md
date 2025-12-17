# OtterCreatAlpha 3.6 更新公告

## 🚀 核心更新概览

OtterCreatAlpha 3.6 版本集中解决了**透明窗口体验**、**WebView2 交互性**以及**分层窗口输入穿透**等核心问题。本次更新引入了全新的 DWM 玻璃透明模式，彻底重构了透明窗口的实现方式，并为 WebView2 增加了虚拟鼠标支持，使得在全透明穿透模式下依然保持丰富的交互能力。

---

## ✨ 新增功能

### 1. DWM 全透明玻璃模式 (Borderless Glass)
- **新特性**: 引入 `EnableBorderlessGlass()` API。
- **改进**: 废弃了基于 `LWA_COLORKEY` 的旧版透明方案（该方案不支持半透明像素）。
- **效果**: 现在支持真正的 Alpha 通道混合，可以绘制任意透明度（如 1% 不透明度）的颜色，而不会导致颜色丢失或显示异常。
- **优势**: 
    - 性能更高（GPU 合成）。
    - 视觉效果更佳（支持磨砂、半透明遮罩）。
    - 解决了“透明色即穿透”导致的交互死角问题。

### 2. WebView2 虚拟鼠标系统 (Virtual Mouse System)
- **新特性**: 新增 `EnableVirtualMouse(bool)` 和 `UpdateVirtualMouse()` 接口。
- **原理**: 通过 C++ 捕获全局鼠标状态，注入 JavaScript 实时模拟 DOM 事件。
- **功能**:
    - 在网页中渲染跟随系统的自定义光标。
    - 即使在点击穿透模式下，也能通过虚拟事件触发网页元素的 `hover`、`click`、`active` 状态。
    - 智能识别遮挡：当窗口被其他应用覆盖时，虚拟鼠标自动失效，避免误操作。

### 3. 智能输入穿透 (Smart Input Penetration)
- **新特性**: 优化了 `WM_NCHITTEST` 消息处理逻辑。
- **逻辑**:
    - **子控件区域**（如 WebView）：保留交互，正常响应鼠标。
    - **边缘区域**：保留 `RESIZE` 能力，允许调整窗口大小。
    - **空白/透明区域**：返回 `HTTRANSPARENT`，实现物理级鼠标穿透，点击直接作用于桌面或下层应用。

---

## 🛠️ 修复与优化

### 1. 窗口拖动同步修复
- **问题**: 拖动主窗口时，WebView2 内容在拖动结束后才“瞬移”到新位置，动画丢失。
- **修复**: 在 `OtterWebView2Renderer` 中增加了 `NotifyParentWindowPositionChanged()`，并在主窗口的 `WM_MOVE` 事件中实时调用。
- **结果**: WebView2 控件现在与主窗口完美同步，拖动过程丝滑无滞后。

### 2. 交互体验优化
- **HTML 模板更新**: 移除了导致误判的半透明棋盘格背景，改用纯净透明背景。
- **反馈机制**: 移除了侵入式的 `alert()` 弹窗，改为按钮颜色变化的视觉反馈，避免打断用户操作流。
- **焦点管理**: 初始化时强制赋予 WebView2 焦点，解决启动后需点击一次才能输入的 Bug。

### 3. 编译与依赖修复
- **DatabaseHandler**: 修复了 20+ 处编译错误（包括未定义的 `sqlite3` 类型、成员变量可见性问题等），确保数据库模块稳定运行。
- **构造函数匹配**: 修复了 `OtterWebView2Renderer` 构造函数参数不匹配导致的 E0289 错误。

---

## 📝 开发者迁移指南

### 启用透明窗口
旧代码：
```cpp
WindowS->SetLayeredAttributes(255, RGB(0,0,0), LWA_COLORKEY);
renderer->Clear(Otter::Graphics2D::Colors::Black());
```

新代码（推荐）：
```cpp
// 1. 创建时使用 BORDERLESS 样式
std::unique_ptr<Otter::OtterWindow> WindowS = std::make_unique<Otter::OtterWindow>(..., Otter::BORDERLESS);

// 2. 启用 DWM 玻璃效果
WindowS->EnableBorderlessGlass();

// 3. 渲染循环中清除为全透明
renderer->Clear(D2D1::ColorF(0, 0, 0, 0));
```

### 启用虚拟鼠标
```cpp
// 在 WebView 初始化回调中启用
webview.SetInitializedCallback([&webview]() {
    webview.EnableVirtualMouse(true);
});

// 在窗口更新循环中调用更新
WindowS->SetUpdateCallback([&webview](double deltaTime) {
    webview.UpdateVirtualMouse();
});
```

---

**OtterEngine Team**
*2025-12-12*
