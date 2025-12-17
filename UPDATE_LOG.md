# O3S 项目更新公告 - v3.5 Alpha

**发布日期**: 2025-12-12
**开发者**: Otter Creative Engine Team

---

## 🚀 核心技术突破

### 1. DWM 玻璃级透明渲染
放弃了传统的 `SetLayeredWindowAttributes` 方案，全面转向 **Windows DWM (Desktop Window Manager)** 接口。
- **新特性**: `EnableBorderlessGlass()`
- **效果**: 实现了完美的像素级 Alpha 通道混合。窗口背景现在是真正的“空气”，不再有任何颜色残留。
- **优势**: 解决了旧方案中半透明像素显示为黑色的渲染错误。

### 2. 独创“虚拟鼠标”交互系统
为了解决 Windows 透明窗口“能看不能点”或“能点不能穿透”的二选一难题，我们开发了 **Virtual Mouse Injection** 技术。
- **原理**: C++ 层捕获全局鼠标坐标与状态 -> 实时计算窗口覆盖关系 -> JS 注入 WebView -> 模拟 DOM 事件。
- **结果**: 
  - 鼠标在**透明区域**：直接穿透，操作下层桌面/应用。
  - 鼠标在**网页内容上**：被虚拟鼠标拦截，正常触发 Hover/Click 事件。
- **配置**: 仅需一行代码 `webview.EnableVirtualMouse(true)` 即可启用。

### 3. 全新 UI 视觉语言
- 重构了 `index.html`，采用 **Glassmorphism (深色磨砂玻璃)** 设计风格。
- 引入动态光晕背景与霓虹光效，展示 WebView2 强大的渲染能力。
- 完全响应式布局，自适应任意窗口尺寸。

---

## 🛠️ 底层优化
- **Main.cpp 重构**: 代码量减少 40%，逻辑更清晰。移除了冗余的测试代码，保留纯净的单一入口。
- **OtterWindow 升级**: 增强了无边框窗口 (`BORDERLESS`) 的消息处理，优化了 `WM_NCHITTEST` 判定逻辑，支持原生边缘拖拽调整大小。

---

## 📝 下一步计划
- [ ] 支持更多 WebView2 扩展 API。
- [ ] 优化虚拟鼠标在高刷新率下的平滑度。
- [ ] 添加更多桌面小组件示例。

> *Otter - Make C++ Creative Again.*
