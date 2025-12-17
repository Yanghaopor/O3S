# Otter2D.h 开发手册

## 概述

Otter2D.h 是 Otter 框架的 2D 图形渲染插件，基于 Direct2D 和 DirectWrite 提供高性能的 2D 图形渲染功能。该模块提供了丰富的绘图 API、文本渲染、动画效果和颜色管理功能。

### 依赖关系
- **核心依赖**: Otter.h (必须)
- **DirectX 依赖**: OtterDX.h (必须)
- **NuGet 包**: Microsoft.Web.WebView2, Microsoft.Windows.ImplementationLibrary, WebView2.Runtime.X64
- **系统要求**: Windows 10+，DirectX 11+，Visual Studio 2022，C++17

### 命名空间结构
```cpp
namespace Otter {
    namespace Graphics2D {
        // 主要渲染功能
        namespace TextAlignment { /* 文本对齐枚举 */ }
        namespace WordWrapping { /* 文本换行枚举 */ }
        class Renderer { /* 主要渲染器类 */ }
        namespace Colors { /* 预定义颜色 */ }
        class DrawingContext { /* 绘图上下文辅助类 */ }
    }
}

namespace EasingFunctions {
    // 缓动函数工具
}

class AdvancedSmoothTransition { /* 高级平滑过渡动画 */ }
class SimpleSmoothTransition { /* 简单平滑过渡动画 */ }
```

## Graphics2D 命名空间

### TextAlignment 命名空间

#### Horizontal 枚举
水平文本对齐方式，映射到 DirectWrite 的文本对齐常量。

```cpp
enum Horizontal {
    Left = DWRITE_TEXT_ALIGNMENT_LEADING,      // 左对齐（默认）
    Centers = DWRITE_TEXT_ALIGNMENT_CENTER,     // 居中对齐
    Right = DWRITE_TEXT_ALIGNMENT_TRAILING,     // 右对齐
    Justified = DWRITE_TEXT_ALIGNMENT_JUSTIFIED // 两端对齐
};
```

**参数说明**:
- `Left`: 文本左对齐，从布局矩形的左侧开始
- `Centers`: 文本居中对齐，在布局矩形中水平居中
- `Right`: 文本右对齐，从布局矩形的右侧开始
- `Justified`: 文本两端对齐，自动调整单词间距以填充整行

#### Vertical 枚举
垂直文本对齐方式，映射到 DirectWrite 的段落对齐常量。

```cpp
enum Vertical {
    Top = DWRITE_PARAGRAPH_ALIGNMENT_NEAR,    // 顶部对齐
    Centerr = DWRITE_PARAGRAPH_ALIGNMENT_CENTER, // 垂直居中对齐
    Bottom = DWRITE_PARAGRAPH_ALIGNMENT_FAR   // 底部对齐
};
```

**参数说明**:
- `Top`: 文本顶部对齐，从布局矩形的顶部开始
- `Centerr`: 文本垂直居中对齐，在布局矩形中垂直居中
- `Bottom`: 文本底部对齐，从布局矩形的底部开始

### WordWrapping 命名空间

#### Type 枚举
文本换行方式，控制文本在到达布局边界时的行为。

```cpp
enum Type {
    NoWrap = DWRITE_WORD_WRAPPING_NO_WRAP,           // 不换行
    Wrap = DWRITE_WORD_WRAPPING_WRAP,                // 在单词边界换行
    EmergencyBreak = DWRITE_WORD_WRAPPING_EMERGENCY_BREAK, // 紧急换行（字符边界）
    WholeWord = DWRITE_WORD_WRAPPING_WHOLE_WORD,     // 整词换行
    Character = DWRITE_WORD_WRAPPING_CHARACTER       // 字符边界换行
};
```

**参数说明**:
- `NoWrap`: 文本不换行，超出布局边界的部分将被裁剪
- `Wrap`: 在单词边界自动换行，保持单词完整性
- `EmergencyBreak`: 在紧急情况下换行，可能在单词中间断开
- `WholeWord`: 确保换行发生在单词边界，避免单词被断开
- `Character`: 在字符边界换行，适用于中日韩等语言

## Renderer 类

Renderer 类是 Otter2D 的核心渲染器，负责管理 Direct2D 资源、处理绘图操作和文本渲染。

### 构造函数和析构函数

#### 构造函数
```cpp
Renderer();
```

**功能**: 创建 Renderer 实例，初始化内部状态变量。

**注意事项**:
- 构造函数仅初始化成员变量，不创建 Direct2D 资源
- 实际的 Direct2D 设备创建在 Initialize() 方法中进行
- 创建后必须调用 Initialize() 方法才能使用渲染功能

#### 析构函数
```cpp
~Renderer();
```

**功能**: 清理所有 Direct2D 资源，释放内存。

**自动清理**:
- 释放所有缓存的笔刷、文本格式、位图和文本布局
- 销毁 Direct2D 设备和上下文
- 清理变换堆栈和图层状态

### 初始化方法

#### Initialize (OtterWindow 版本)
```cpp
bool Initialize(OtterWindow* window);
```

**参数**:
- `window`: OtterWindow 指针，提供窗口句柄和尺寸信息

**返回值**:
- `true`: 初始化成功
- `false`: 初始化失败

**功能**: 使用 OtterWindow 对象初始化渲染器。

**实现原理**:
1. 从 OtterWindow 获取窗口句柄 (HWND)
2. 获取窗口客户区尺寸
3. 创建 Direct2D 设备和上下文
4. 初始化 DirectWrite 工厂
5. 设置默认抗锯齿模式

#### Initialize (HWND 版本)
```cpp
bool Initialize(HWND hwnd, UINT width, UINT height);
```

**参数**:
- `hwnd`: 窗口句柄，必须是有效的窗口句柄
- `width`: 渲染目标宽度（像素）
- `height`: 渲染目标高度（像素）

**返回值**:
- `true`: 初始化成功
- `false`: 初始化失败

**功能**: 使用原始窗口句柄和尺寸初始化渲染器。

**使用场景**:
- 当不使用 OtterWindow 但需要 2D 渲染功能时
- 在自定义窗口或控件中集成 2D 渲染

### 透明模式控制

#### EnableTransparency
```cpp
void EnableTransparency(bool enable, const D2D1_COLOR_F& transparentColor = D2D1::ColorF(0, 0, 0, 0));
```

**参数**:
- `enable`: 是否启用透明模式
- `transparentColor`: 透明颜色（默认纯黑色透明）

**功能**: 启用或禁用窗口透明模式。

**实现原理**:
- 启用时设置分层窗口属性
- 使用指定的透明颜色作为 chroma key
- 自动重新创建渲染目标以适应透明模式

#### ClearTransparent
```cpp
void ClearTransparent();
```

**功能**: 清除透明背景，使用完全透明的颜色填充渲染目标。

**使用场景**:
- 在透明模式下开始新帧时
- 需要完全透明背景的 UI 元素

### 帧控制

#### BeginFrame
```cpp
bool BeginFrame();
```

**返回值**:
- `true`: 帧开始成功
- `false`: 帧开始失败（设备丢失或其他错误）

**功能**: 开始新渲染帧，准备绘图操作。

**必须调用**: 在每次渲染循环开始时调用

#### EndFrame
```cpp
bool EndFrame();
```

**返回值**:
- `true`: 帧结束成功
- `false`: 帧结束失败

**功能**: 结束当前渲染帧，提交所有绘图操作。

**必须调用**: 在每次渲染循环结束时调用

### 设备上下文访问

#### GetDeviceContext
```cpp
ID2D1DeviceContext* GetDeviceContext() const;
```

**返回值**: Direct2D 设备上下文指针

**功能**: 获取底层的 Direct2D 设备上下文。

**使用场景**:
- 需要执行高级 Direct2D 操作时
- 集成第三方 Direct2D 组件时

### 基本绘图操作

#### DrawPoint - 绘制点
```cpp
void DrawPoint(float x, float y, const D2D1_COLOR_F& color, float size = 1.0f);
```

**参数**:
- `x`: 点的 X 坐标
- `y`: 点的 Y 坐标
- `color`: 点的颜色
- `size`: 点的大小（默认 1.0f）

**功能**: 在指定位置绘制一个点。

#### DrawLine - 绘制线条
```cpp
void DrawLine(float x1, float y1, float x2, float y2, const D2D1_COLOR_F& color, float strokeWidth = 1.0f);
```

**参数**:
- `x1`, `y1`: 起点坐标
- `x2`, `y2`: 终点坐标
- `color`: 线条颜色
- `strokeWidth`: 线条宽度（默认 1.0f）

**功能**: 在两点之间绘制一条直线。

#### DrawRect - 绘制矩形（坐标版本）
```cpp
void DrawRect(float x, float y, float width, float height, const D2D1_COLOR_F& color, float strokeWidth = 1.0f);
```

**参数**:
- `x`, `y`: 矩形左上角坐标
- `width`, `height`: 矩形尺寸
- `color`: 边框颜色
- `strokeWidth`: 边框宽度（默认 1.0f）

**功能**: 绘制矩形边框。

#### DrawRect - 绘制矩形（RECT 版本）
```cpp
void DrawRect(const RECT& rect, const D2D1_COLOR_F& color, float strokeWidth = 1.0f);
```

**参数**:
- `rect`: Windows RECT 结构
- `color`: 边框颜色
- `strokeWidth`: 边框宽度（默认 1.0f）

**功能**: 使用 Windows RECT 结构绘制矩形边框。

#### FillRect - 填充矩形（坐标版本）
```cpp
void FillRect(float x, float y, float width, float height, const D2D1_COLOR_F& color);
```

**参数**:
- `x`, `y`: 矩形左上角坐标
- `width`, `height`: 矩形尺寸
- `color`: 填充颜色

**功能**: 填充实心矩形。

#### FillRect - 填充矩形（RECT 版本）
```cpp
void FillRect(const RECT& rect, const D2D1_COLOR_F& color);
```

**参数**:
- `rect`: Windows RECT 结构
- `color`: 填充颜色

**功能**: 使用 Windows RECT 结构填充实心矩形。

#### DrawCircle - 绘制圆形
```cpp
void DrawCircle(float centerX, float centerY, float radius, const D2D1_COLOR_F& color, float strokeWidth = 1.0f);
```

**参数**:
- `centerX`, `centerY`: 圆心坐标
- `radius`: 圆半径
- `color`: 边框颜色
- `strokeWidth`: 边框宽度（默认 1.0f）

**功能**: 绘制圆形边框。

#### FillCircle - 填充圆形
```cpp
void FillCircle(float centerX, float centerY, float radius, const D2D1_COLOR_F& color);
```

**参数**:
- `centerX`, `centerY`: 圆心坐标
- `radius`: 圆半径
- `color`: 填充颜色

**功能**: 填充实心圆形。

#### DrawEllipse - 绘制椭圆
```cpp
void DrawEllipse(float centerX, float centerY, float radiusX, float radiusY, const D2D1_COLOR_F& color, float strokeWidth = 1.0f);
```

**参数**:
- `centerX`, `centerY`: 椭圆中心坐标
- `radiusX`: X 轴半径
- `radiusY`: Y 轴半径
- `color`: 边框颜色
- `strokeWidth`: 边框宽度（默认 1.0f）

**功能**: 绘制椭圆边框。

#### FillEllipse - 填充椭圆
```cpp
void FillEllipse(float centerX, float centerY, float radiusX, float radiusY, const D2D1_COLOR_F& color);
```

**参数**:
- `centerX`, `centerY`: 椭圆中心坐标
- `radiusX`: X 轴半径
- `radiusY`: Y 轴半径
- `color`: 填充颜色

**功能**: 填充实心椭圆。

#### DrawRoundedRect - 绘制圆角矩形
```cpp
void DrawRoundedRect(float x, float y, float width, float height, float radius, const D2D1_COLOR_F& color, float strokeWidth = 1.0f);
```

**参数**:
- `x`, `y`: 矩形左上角坐标
- `width`, `height`: 矩形尺寸
- `radius`: 圆角半径
- `color`: 边框颜色
- `strokeWidth`: 边框宽度（默认 1.0f）

**功能**: 绘制圆角矩形边框。

#### FillRoundedRect - 填充圆角矩形
```cpp
void FillRoundedRect(float x, float y, float width, float height, float radius, const D2D1_COLOR_F& color);
```

**参数**:
- `x`, `y`: 矩形左上角坐标
- `width`, `height`: 矩形尺寸
- `radius`: 圆角半径
- `color`: 填充颜色

**功能**: 填充实心圆角矩形。

#### DrawPolygon - 绘制多边形
```cpp
void DrawPolygon(const std::vector<D2D1_POINT_2F>& points, const D2D1_COLOR_F& color, float strokeWidth = 1.0f);
```

**参数**:
- `points`: 多边形顶点坐标数组
- `color`: 边框颜色
- `strokeWidth`: 边框宽度（默认 1.0f）

**功能**: 绘制多边形边框。

#### FillPolygon - 填充多边形
```cpp
void FillPolygon(const std::vector<D2D1_POINT_2F>& points, const D2D1_COLOR_F& color);
```

**参数**:
- `points`: 多边形顶点坐标数组
- `color`: 填充颜色

**功能**: 填充实心多边形。

#### DrawBezier - 绘制贝塞尔曲线
```cpp
void DrawBezier(float x1, float y1, float x2, float y2, float cx1, float cy1, float cx2, float cy2, const D2D1_COLOR_F& color, float strokeWidth = 1.0f);
```

**参数**:
- `x1`, `y1`: 起点坐标
- `x2`, `y2`: 终点坐标
- `cx1`, `cy1`: 第一个控制点坐标
- `cx2`, `cy2`: 第二个控制点坐标
- `color`: 曲线颜色
- `strokeWidth`: 曲线宽度（默认 1.0f）

**功能**: 绘制三次贝塞尔曲线。

### 文本渲染

#### DrawText - 基本文本渲染
```cpp
void DrawText(const std::wstring& text, float x, float y, float width, float height, const D2D1_COLOR_F& color,
    const std::wstring& fontFamily = L"Arial", float fontSize = 12.0f,
    DWRITE_FONT_WEIGHT fontWeight = DWRITE_FONT_WEIGHT_NORMAL,
    DWRITE_FONT_STYLE fontStyle = DWRITE_FONT_STYLE_NORMAL,
    DWRITE_TEXT_ALIGNMENT textAlignment = DWRITE_TEXT_ALIGNMENT_LEADING,
    D2D1_TEXT_ANTIALIAS_MODE antialiasMode = D2D1_TEXT_ANTIALIAS_MODE_DEFAULT);
```

**参数**:
- `text`: 要渲染的文本内容（宽字符串）
- `x`, `y`: 文本布局矩形左上角坐标
- `width`, `height`: 文本布局矩形尺寸
- `color`: 文本颜色
- `fontFamily`: 字体家族名称（默认 "Arial"）
- `fontSize`: 字体大小（默认 12.0f）
- `fontWeight`: 字体粗细（默认正常）
- `fontStyle`: 字体样式（默认正常）
- `textAlignment`: 文本水平对齐方式（默认左对齐）
- `antialiasMode`: 文本抗锯齿模式（默认系统默认）

**功能**: 在指定矩形内渲染文本，自动处理文本格式创建和缓存。

#### 文本抗锯齿控制

##### EnableTextAntialiasing
```cpp
void EnableTextAntialiasing(bool enable = true);
```

**参数**:
- `enable`: 是否启用文本抗锯齿（默认启用）

**功能**: 便捷方法，启用或禁用文本抗锯齿。

**实现**:
- 启用时使用 ClearType 抗锯齿
- 禁用时使用别名模式（无抗锯齿）

##### DisableTextAntialiasing
```cpp
void DisableTextAntialiasing();
```

**功能**: 禁用文本抗锯齿，使用别名模式。

**使用场景**:
- 颜色键透明模式下需要禁用抗锯齿
- 需要像素精确的文本渲染时

##### SetTextClearTypeAntialiasing
```cpp
void SetTextClearTypeAntialiasing();
```

**功能**: 设置 ClearType 抗锯齿模式。

**特点**:
- 提供最高质量的文本渲染
- 利用 LCD 子像素渲染技术
- 需要不透明的背景才能正常工作

##### SetTextGrayscaleAntialiasing
```cpp
void SetTextGrayscaleAntialiasing();
```

**功能**: 设置灰度抗锯齿模式。

**特点**:
- 在透明背景上工作良好
- 质量低于 ClearType 但兼容性更好
- 适合半透明 UI 元素

#### DrawTextLayout - 文本布局渲染（重载1）
```cpp
void DrawTextLayout(const std::wstring& text, float x, float y, float width, float height,
    const D2D1_COLOR_F& color, IDWriteTextFormat* textFormat = nullptr);
```

**参数**:
- `text`: 要渲染的文本内容
- `x`, `y`: 渲染位置坐标
- `width`, `height`: 文本布局边界尺寸
- `color`: 文本颜色
- `textFormat`: 自定义文本格式（如为 nullptr 则使用默认格式）

**功能**: 使用自定义文本格式渲染文本布局。

#### DrawTextLayout - 文本布局渲染（重载2）
```cpp
void DrawTextLayout(const std::wstring& text, float x, float y, float width, float height,
    const D2D1_COLOR_F& color, const std::wstring& fontFamily, float fontSize,
    DWRITE_FONT_WEIGHT fontWeight = DWRITE_FONT_WEIGHT_NORMAL,
    DWRITE_FONT_STYLE fontStyle = DWRITE_FONT_STYLE_NORMAL,
    DWRITE_TEXT_ALIGNMENT textAlignment = DWRITE_TEXT_ALIGNMENT_LEADING,
    DWRITE_PARAGRAPH_ALIGNMENT paragraphAlignment = DWRITE_PARAGRAPH_ALIGNMENT_NEAR,
    DWRITE_WORD_WRAPPING wordWrapping = DWRITE_WORD_WRAPPING_WRAP);
```

**参数**:
- 前6个参数同基本版本
- `fontFamily`: 字体家族名称
- `fontSize`: 字体大小
- `fontWeight`: 字体粗细
- `fontStyle`: 字体样式
- `textAlignment`: 水平对齐方式
- `paragraphAlignment`: 垂直对齐方式
- `wordWrapping`: 文本换行方式

**功能**: 使用详细字体参数渲染文本布局。

#### CreateTextLayout - 创建文本布局（重载1）
```cpp
Microsoft::WRL::ComPtr<IDWriteTextLayout> CreateTextLayout(const std::wstring& text,
    float maxWidth, float maxHeight, IDWriteTextFormat* textFormat);
```

**参数**:
- `text`: 文本内容
- `maxWidth`: 最大布局宽度
- `maxHeight`: 最大布局高度
- `textFormat`: 文本格式对象

**返回值**: IDWriteTextLayout 智能指针

**功能**: 创建文本布局对象，用于高级文本操作。

#### CreateTextLayout - 创建文本布局（重载2）
```cpp
Microsoft::WRL::ComPtr<IDWriteTextLayout> CreateTextLayout(const std::wstring& text,
    float maxWidth, float maxHeight, const std::wstring& fontFamily, float fontSize,
    DWRITE_FONT_WEIGHT fontWeight = DWRITE_FONT_WEIGHT_NORMAL,
    DWRITE_FONT_STYLE fontStyle = DWRITE_FONT_STYLE_NORMAL,
    DWRITE_TEXT_ALIGNMENT textAlignment = DWRITE_TEXT_ALIGNMENT_LEADING,
    DWRITE_PARAGRAPH_ALIGNMENT paragraphAlignment = DWRITE_PARAGRAPH_ALIGNMENT_NEAR,
    DWRITE_WORD_WRAPPING wordWrapping = DWRITE_WORD_WRAPPING_WRAP);
```

**参数**:
- 文本内容和尺寸参数
- 详细的字体和布局参数

**返回值**: IDWriteTextLayout 智能指针

**功能**: 使用详细参数创建文本布局对象。

#### DrawTextLayout (IDWriteTextLayout 版本)
```cpp
void DrawTextLayout(IDWriteTextLayout* textLayout, float x, float y, const D2D1_COLOR_F& color);
```

**参数**:
- `textLayout`: 预先创建的文本布局对象
- `x`, `y`: 渲染位置坐标
- `color`: 文本颜色

**功能**: 渲染预先创建的文本布局对象。

**使用场景**:
- 需要重复渲染相同文本内容时
- 需要精确控制文本布局时

### 文本测量

#### MeasureText - 测量文本尺寸
```cpp
D2D1_SIZE_F MeasureText(const std::wstring& text, float maxWidth, float maxHeight,
    IDWriteTextFormat* textFormat = nullptr);
```

**参数**:
- `text`: 要测量的文本内容
- `maxWidth`: 最大允许宽度
- `maxHeight`: 最大允许高度
- `textFormat`: 文本格式（如为 nullptr 则使用默认格式）

**返回值**: D2D1_SIZE_F 结构，包含文本的实际尺寸

**功能**: 测量文本在指定约束下的渲染尺寸。

#### MeasureTextLayout - 测量文本布局尺寸
```cpp
D2D1_SIZE_F MeasureTextLayout(IDWriteTextLayout* textLayout);
```

**参数**:
- `textLayout`: 文本布局对象

**返回值**: D2D1_SIZE_F 结构，包含文本布局的实际尺寸

**功能**: 测量预先创建的文本布局对象的渲染尺寸。

### 文本格式设置

#### SetTextFormatProperties
```cpp
void SetTextFormatProperties(IDWriteTextFormat* textFormat,
    DWRITE_TEXT_ALIGNMENT textAlignment = DWRITE_TEXT_ALIGNMENT_LEADING,
    DWRITE_PARAGRAPH_ALIGNMENT paragraphAlignment = DWRITE_PARAGRAPH_ALIGNMENT_NEAR,
    DWRITE_WORD_WRAPPING wordWrapping = DWRITE_WORD_WRAPPING_WRAP,
    DWRITE_READING_DIRECTION readingDirection = DWRITE_READING_DIRECTION_LEFT_TO_RIGHT,
    DWRITE_FLOW_DIRECTION flowDirection = DWRITE_FLOW_DIRECTION_TOP_TO_BOTTOM);
```

**参数**:
- `textFormat`: 要设置的文本格式对象
- `textAlignment`: 水平对齐方式
- `paragraphAlignment`: 垂直对齐方式
- `wordWrapping`: 换行方式
- `readingDirection`: 阅读方向
- `flowDirection`: 文本流方向

**功能**: 设置文本格式对象的各项属性。

### 字体回退和系统字体

#### SetFontFallback
```cpp
bool SetFontFallback(const std::wstring& primaryFont,
    const std::vector<std::wstring>& fallbackFonts);
```

**参数**:
- `primaryFont`: 主字体名称
- `fallbackFonts`: 回退字体名称列表

**返回值**:
- `true`: 字体回退设置成功
- `false`: 设置失败

**功能**: 设置字体回退链，当主字体缺少字符时使用回退字体。

#### GetSystemFontCollection
```cpp
Microsoft::WRL::ComPtr<IDWriteFontCollection> GetSystemFontCollection();
```

**返回值**: 系统字体集合的智能指针

**功能**: 获取系统安装的字体集合。

### 几何图形渲染

#### DrawGeometry
```cpp
void DrawGeometry(ID2D1Geometry* geometry, const D2D1_COLOR_F& color, float strokeWidth = 1.0f);
```

**参数**:
- `geometry`: Direct2D 几何图形对象
- `color`: 边框颜色
- `strokeWidth`: 边框宽度（默认 1.0f）

**功能**: 渲染自定义几何图形的边框。

#### FillGeometry
```cpp
void FillGeometry(ID2D1Geometry* geometry, const D2D1_COLOR_F& color);
```

**参数**:
- `geometry`: Direct2D 几何图形对象
- `color`: 填充颜色

**功能**: 填充自定义几何图形。

### 位图渲染

#### DrawBitmap (重载1 - 基本渲染)
```cpp
void DrawBitmap(ID2D1Bitmap* bitmap, float x, float y, float opacity = 1.0f);
```

**参数**:
- `bitmap`: Direct2D 位图对象
- `x`, `y`: 渲染位置坐标
- `opacity`: 不透明度（0.0-1.0，默认 1.0）

**功能**: 在位图原始尺寸下渲染位图。

#### DrawBitmap (重载2 - 缩放渲染)
```cpp
void DrawBitmap(ID2D1Bitmap* bitmap, float x, float y, float width, float height, float opacity = 1.0f);
```

**参数**:
- `bitmap`: Direct2D 位图对象
- `x`, `y`: 渲染位置坐标
- `width`, `height`: 渲染尺寸
- `opacity`: 不透明度（0.0-1.0，默认 1.0）

**功能**: 在指定尺寸下渲染位图（自动缩放）。

#### DrawBitmap (重载3 - RECT 渲染)
```cpp
void DrawBitmap(ID2D1Bitmap* bitmap, const RECT& destRect, float opacity = 1.0f);
```

**参数**:
- `bitmap`: Direct2D 位图对象
- `destRect`: 目标矩形区域
- `opacity`: 不透明度（0.0-1.0，默认 1.0）

**功能**: 使用 Windows RECT 结构指定渲染区域。

#### DrawBitmap (重载4 - 源矩形渲染)
```cpp
void DrawBitmap(ID2D1Bitmap* bitmap, const RECT& destRect, const RECT& sourceRect, float opacity = 1.0f);
```

**参数**:
- `bitmap`: Direct2D 位图对象
- `destRect`: 目标矩形区域
- `sourceRect`: 源矩形区域（位图的部分区域）
- `opacity`: 不透明度（0.0-1.0，默认 1.0）

**功能**: 渲染位图的指定部分到目标区域。

### 渐变填充

#### FillRectWithLinearGradient
```cpp
void FillRectWithLinearGradient(float x, float y, float width, float height,
    const std::vector<D2D1_GRADIENT_STOP>& stops,
    D2D1_POINT_2F startPoint, D2D1_POINT_2F endPoint);
```

**参数**:
- `x`, `y`: 矩形左上角坐标
- `width`, `height`: 矩形尺寸
- `stops`: 渐变停止点数组
- `startPoint`: 渐变起点
- `endPoint`: 渐变终点

**功能**: 使用线性渐变填充矩形。

#### FillRectWithRadialGradient
```cpp
void FillRectWithRadialGradient(float x, float y, float width, float height,
    const std::vector<D2D1_GRADIENT_STOP>& stops,
    D2D1_POINT_2F center, D2D1_POINT_2F gradientOrigin,
    float radiusX, float radiusY);
```

**参数**:
- `x`, `y`: 矩形左上角坐标
- `width`, `height`: 矩形尺寸
- `stops`: 渐变停止点数组
- `center`: 渐变中心点
- `gradientOrigin`: 渐变原点
- `radiusX`: X 轴半径
- `radiusY`: Y 轴半径

**功能**: 使用径向渐变填充矩形。

### 变换操作

#### PushTransform
```cpp
void PushTransform();
```

**功能**: 保存当前变换矩阵到堆栈。

#### PopTransform
```cpp
void PopTransform();
```

**功能**: 从堆栈恢复变换矩阵。

#### Translate
```cpp
void Translate(float x, float y);
```

**参数**:
- `x`: X 轴平移量
- `y`: Y 轴平移量

**功能**: 平移当前变换矩阵。

#### Rotate
```cpp
void Rotate(float angle);
```

**参数**:
- `angle`: 旋转角度（度）

**功能**: 旋转当前变换矩阵（角度制）。

#### RotateRadians
```cpp
void RotateRadians(float angle);
```

**参数**:
- `angle`: 旋转角度（弧度）

**功能**: 旋转当前变换矩阵（弧度制）。

#### Scale
```cpp
void Scale(float scaleX, float scaleY);
```

**参数**:
- `scaleX`: X 轴缩放比例
- `scaleY`: Y 轴缩放比例

**功能**: 缩放当前变换矩阵。

#### ResetTransform
```cpp
void ResetTransform();
```

**功能**: 重置变换矩阵为单位矩阵。

### 图层和裁剪

#### PushLayer
```cpp
void PushLayer(const D2D1_RECT_F& bounds);
```

**参数**:
- `bounds`: 图层边界矩形

**功能**: 创建新图层，后续绘图操作将在该图层上进行。

#### PopLayer
```cpp
void PopLayer();
```

**功能**: 结束当前图层，将图层内容合并到父图层。

#### PushClip
```cpp
void PushClip(const D2D1_RECT_F& clipRect);
```

**参数**:
- `clipRect`: 裁剪矩形区域

**功能**: 设置裁剪区域，后续绘图操作将被限制在该区域内。

#### PopClip
```cpp
void PopClip();
```

**功能**: 恢复之前的裁剪状态。

### 资源创建

#### CreateSolidColorBrush
```cpp
ID2D1SolidColorBrush* CreateSolidColorBrush(const D2D1_COLOR_F& color);
```

**参数**:
- `color`: 笔刷颜色

**返回值**: Direct2D 实心颜色笔刷指针

**功能**: 创建实心颜色笔刷，自动缓存重复颜色。

#### CreateBitmapFromFile
```cpp
ID2D1Bitmap* CreateBitmapFromFile(const std::wstring& filePath);
```

**参数**:
- `filePath`: 图像文件路径

**返回值**: Direct2D 位图指针

**功能**: 从文件创建位图。

#### CreateBitmapFromResource
```cpp
ID2D1Bitmap* CreateBitmapFromResource(int resourceId);
```

**参数**:
- `resourceId`: 资源 ID

**返回值**: Direct2D 位图指针

**功能**: 从应用程序资源创建位图。

#### CreateBitmapFromMemory
```cpp
ID2D1Bitmap* CreateBitmapFromMemory(const void* data, UINT width, UINT height, UINT stride);
```

**参数**:
- `data`: 图像数据指针
- `width`: 图像宽度
- `height`: 图像高度
- `stride`: 图像行跨度

**返回值**: Direct2D 位图指针

**功能**: 从内存数据创建位图。

#### CreateTextFormat
```cpp
IDWriteTextFormat* CreateTextFormat(const std::wstring& fontFamily, float fontSize,
    DWRITE_FONT_WEIGHT fontWeight = DWRITE_FONT_WEIGHT_NORMAL,
    DWRITE_FONT_STYLE fontStyle = DWRITE_FONT_STYLE_NORMAL);
```

**参数**:
- `fontFamily`: 字体家族名称
- `fontSize`: 字体大小
- `fontWeight`: 字体粗细
- `fontStyle`: 字体样式

**返回值**: DirectWrite 文本格式指针

**功能**: 创建文本格式对象，自动缓存重复配置。

### 状态查询和尺寸管理

#### IsInitialized
```cpp
bool IsInitialized() const;
```

**返回值**:
- `true`: 渲染器已初始化
- `false`: 渲染器未初始化

**功能**: 检查渲染器是否已成功初始化。

#### GetWidth
```cpp
UINT GetWidth() const;
```

**返回值**: 当前渲染目标宽度（像素）

**功能**: 获取渲染目标的当前宽度。

#### GetHeight
```cpp
UINT GetHeight() const;
```

**返回值**: 当前渲染目标高度（像素）

**功能**: 获取渲染目标的当前高度。

#### Resize
```cpp
void Resize(UINT width, UINT height);
```

**参数**:
- `width`: 新的渲染目标宽度
- `height`: 新的渲染目标高度

**功能**: 调整渲染目标尺寸，重新创建 Direct2D 资源。

### 渲染控制

#### Clear
```cpp
void Clear(const D2D1_COLOR_F& color = D2D1::ColorF(D2D1::ColorF::White));
```

**参数**:
- `color`: 清除颜色（默认白色）

**功能**: 使用指定颜色清除渲染目标。

#### Flush
```cpp
void Flush();
```

**功能**: 强制提交所有挂起的绘图命令。

### 颜色转换工具

#### RGBToColorF
```cpp
D2D1_COLOR_F RGBToColorF(BYTE r, BYTE g, BYTE b, BYTE a = 255);
```

**参数**:
- `r`: 红色分量 (0-255)
- `g`: 绿色分量 (0-255)
- `b`: 蓝色分量 (0-255)
- `a`: 透明度分量 (0-255，默认 255)

**返回值**: D2D1_COLOR_F 结构

**功能**: 将 RGB 颜色值转换为 Direct2D 颜色格式。

#### HSLToColorF
```cpp
D2D1_COLOR_F HSLToColorF(float h, float s, float l, float a = 1.0f);
```

**参数**:
- `h`: 色相 (0.0-360.0)
- `s`: 饱和度 (0.0-1.0)
- `l`: 亮度 (0.0-1.0)
- `a`: 透明度 (0.0-1.0，默认 1.0)

**返回值**: D2D1_COLOR_F 结构

**功能**: 将 HSL 颜色值转换为 Direct2D 颜色格式。

#### HexToColorF
```cpp
D2D1_COLOR_F HexToColorF(const std::wstring& hexColor);
```

**参数**:
- `hexColor`: 十六进制颜色字符串（格式: "#RRGGBB" 或 "#RRGGBBAA"）

**返回值**: D2D1_COLOR_F 结构

**功能**: 将十六进制颜色字符串转换为 Direct2D 颜色格式。

### 窗口事件处理

#### HandleResize
```cpp
void HandleResize(UINT width, UINT height);
```

**参数**:
- `width`: 新的窗口宽度
- `height`: 新的窗口高度

**功能**: 处理窗口尺寸变化事件，自动调整渲染目标。

#### CanRender
```cpp
bool CanRender() const;
```

**返回值**:
- `true`: 可以执行渲染操作
- `false`: 渲染器不可用

**功能**: 检查渲染器是否处于可渲染状态。

### 位图缓存管理

#### LoadBitmapFromFile
```cpp
bool LoadBitmapFromFile(const std::wstring& filePath, const std::wstring& cacheKey = L"");
```

**参数**:
- `filePath`: 图像文件路径
- `cacheKey`: 缓存键（如为空则使用文件路径）

**返回值**:
- `true`: 加载成功
- `false`: 加载失败

**功能**: 从文件加载位图并添加到缓存。

#### DrawCachedBitmap (重载1)
```cpp
bool DrawCachedBitmap(const std::wstring& cacheKey, float x, float y, float opacity = 1.0f);
```

**参数**:
- `cacheKey`: 缓存键
- `x`, `y`: 渲染位置
- `opacity`: 不透明度

**返回值**:
- `true`: 渲染成功
- `false`: 缓存中找不到位图

**功能**: 渲染缓存中的位图（原始尺寸）。

#### DrawCachedBitmap (重载2)
```cpp
bool DrawCachedBitmap(const std::wstring& cacheKey, float x, float y, float width, float height, float opacity = 1.0f);
```

**参数**:
- `cacheKey`: 缓存键
- `x`, `y`: 渲染位置
- `width`, `height`: 渲染尺寸
- `opacity`: 不透明度

**返回值**:
- `true`: 渲染成功
- `false`: 缓存中找不到位图

**功能**: 渲染缓存中的位图（指定尺寸）。

#### UnloadBitmap
```cpp
void UnloadBitmap(const std::wstring& cacheKey);
```

**参数**:
- `cacheKey`: 缓存键

**功能**: 从缓存中移除指定位图。

#### ClearBitmapCache
```cpp
void ClearBitmapCache();
```

**功能**: 清空所有位图缓存。

#### GetCachedBitmap
```cpp
ID2D1Bitmap* GetCachedBitmap(const std::wstring& cacheKey);
```

**参数**:
- `cacheKey`: 缓存键

**返回值**: 缓存的位图指针（如未找到返回 nullptr）

**功能**: 获取缓存中的位图对象。

### 抗锯齿控制

#### SetTextAntialiasMode
```cpp
void SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE mode);
```

**参数**:
- `mode`: 抗锯齿模式

**功能**: 设置文本抗锯齿模式。

#### GetTextAntialiasMode
```cpp
D2D1_TEXT_ANTIALIAS_MODE GetTextAntialiasMode() const;
```

**返回值**: 当前文本抗锯齿模式

**功能**: 获取当前文本抗锯齿模式。

## Colors 命名空间

Colors 命名空间提供了一系列预定义的常用颜色常量，方便快速使用。

### 基本颜色
```cpp
inline D2D1_COLOR_F Black();       // 黑色: (0,0,0,1)
inline D2D1_COLOR_F White();       // 白色: (1,1,1,1)
inline D2D1_COLOR_F Red();         // 红色: (1,0,0,1)
inline D2D1_COLOR_F Green();       // 绿色: (0,1,0,1)
inline D2D1_COLOR_F Blue();        // 蓝色: (0,0,1,1)
inline D2D1_COLOR_F Yellow();      // 黄色: (1,1,0,1)
inline D2D1_COLOR_F Cyan();        // 青色: (0,1,1,1)
inline D2D1_COLOR_F Magenta();     // 洋红色: (1,0,1,1)
inline D2D1_COLOR_F Transparent(); // 完全透明: (0,0,0,0)
```

### 灰度颜色
```cpp
inline D2D1_COLOR_F Gray();        // 灰色: (0.5,0.5,0.5,1)
inline D2D1_COLOR_F LightGray();   // 浅灰色: (0.8,0.8,0.8,1)
inline D2D1_COLOR_F DarkGray();    // 深灰色: (0.2,0.2,0.2,1)
```

### 其他常用颜色
```cpp
inline D2D1_COLOR_F Purple();       // 紫色: (0.5,0,0.5,1)
inline D2D1_COLOR_F DarkGreen();   // 深绿色: (0,0.39,0,1)
inline D2D1_COLOR_F Orange();       // 橙色: (1,0.65,0,1)
inline D2D1_COLOR_F Brown();        // 棕色: (0.65,0.16,0.16,1)
inline D2D1_COLOR_F Pink();         // 粉色: (1,0.75,0.79,1)
inline D2D1_COLOR_F Gold();         // 金色: (1,0.84,0,1)
inline D2D1_COLOR_F Silver();       // 银色: (0.75,0.75,0.75,1)
inline D2D1_COLOR_F DarkBlue();     // 深蓝色: (0,0,0.55,1)
inline D2D1_COLOR_F DarkRed();      // 深红色: (0.55,0,0,1)
inline D2D1_COLOR_F DarkPurple();   // 深紫色: (0.4,0,0.4,1)
inline D2D1_COLOR_F DarkOrange();   // 深橙色: (1,0.55,0,1)
inline D2D1_COLOR_F DarkCyan();     // 深青色: (0,0.55,0.55,1)
inline D2D1_COLOR_F LightBlue();    // 浅蓝色: (0.68,0.85,0.9,1)
inline D2D1_COLOR_F Lime();         // 柠檬绿: (0,1,0,1)
inline D2D1_COLOR_F LightGreen();   // 浅绿色: (0.56,0.93,0.56,1)
inline D2D1_COLOR_F DarkMagenta();  // 深洋红色: (0.55,0,0.55,1)
```

## 全局颜色转换函数

### RGBToColorF (全局版本)
```cpp
D2D1_COLOR_F RGBToColorF(BYTE r, BYTE g, BYTE b, BYTE a = 255);
```

**功能**: 同 Renderer 类中的版本，但作为全局函数提供。

### HSLToColorF (全局版本)
```cpp
D2D1_COLOR_F HSLToColorF(float h, float s, float l, float a = 1.0f);
```

**功能**: 同 Renderer 类中的版本，但作为全局函数提供。

### HexToColorF (全局版本)
```cpp
D2D1_COLOR_F HexToColorF(const std::wstring& hexColor);
```

**功能**: 同 Renderer 类中的版本，但作为全局函数提供。

## DrawingContext 类

DrawingContext 是一个辅助类，提供简化的绘图接口，适合快速原型开发。

### 构造函数
```cpp
DrawingContext(Renderer* renderer);
```

**参数**:
- `renderer`: 底层渲染器指针

**功能**: 创建绘图上下文，绑定到指定的渲染器。

### 便捷绘图方法

#### FillBackground
```cpp
void FillBackground(const D2D1_COLOR_F& color);
```

**参数**:
- `color`: 背景颜色

**功能**: 使用指定颜色填充整个背景。

#### DrawBorder
```cpp
void DrawBorder(float thickness, const D2D1_COLOR_F& color);
```

**参数**:
- `thickness`: 边框厚度
- `color`: 边框颜色

**功能**: 在渲染目标边缘绘制边框。

#### Text
```cpp
void Text(const std::wstring& text, float x, float y, const D2D1_COLOR_F& color,
    const std::wstring& fontFamily = L"Arial", float fontSize = 12.0f);
```

**参数**:
- `text`: 文本内容
- `x`, `y`: 文本位置
- `color`: 文本颜色
- `fontFamily`: 字体家族
- `fontSize`: 字体大小

**功能**: 在指定位置渲染文本。

#### Button
```cpp
void Button(float x, float y, float width, float height, const std::wstring& text,
    const D2D1_COLOR_F& bgColor = Colors::LightGray(),
    const D2D1_COLOR_F& textColor = Colors::Black());
```

**参数**:
- `x`, `y`: 按钮位置
- `width`, `height`: 按钮尺寸
- `text`: 按钮文本
- `bgColor`: 背景颜色（默认浅灰色）
- `textColor`: 文本颜色（默认黑色）

**功能**: 绘制一个带文本的按钮。

## EasingFunctions 命名空间

EasingFunctions 提供了一系列缓动函数，用于创建平滑的动画效果。

### easeOutQuad
```cpp
inline float easeOutQuad(float t);
```

**参数**:
- `t`: 时间进度 (0.0-1.0)

**返回值**: 缓动后的进度值

**功能**: 二次缓出函数，开始快结束慢。

### easeOutCubic
```cpp
inline float easeOutCubic(float t);
```

**功能**: 三次缓出函数，比二次更平滑。

### easeOutExpo
```cpp
inline float easeOutExpo(float t);
```

**功能**: 指数缓出函数，结束时有弹跳效果。

### easeOutBack
```cpp
inline float easeOutBack(float t);
```

**功能**: 回弹缓出函数，结束时略微 overshoot。

### easeOutElastic
```cpp
inline float easeOutElastic(float t);
```

**功能**: 弹性缓出函数，带有弹簧振动效果。

### easeInOutQuad
```cpp
inline float easeInOutQuad(float t);
```

**功能**: 二次缓入缓出函数，开始和结束都慢。

### linear
```cpp
inline float linear(float t);
```

**功能**: 线性函数，无缓动效果。

## AdvancedSmoothTransition 类

高级平滑过渡动画类，支持复杂的多值动画效果。

### 构造函数
```cpp
AdvancedSmoothTransition(int size, std::function<float(float)> easingFunc = EasingFunctions::easeOutCubic);
```

**参数**:
- `size`: 动画值数量
- `easingFunc`: 缓动函数（默认 easeOutCubic）

**功能**: 创建指定大小的动画过渡器。

### updateTargets
```cpp
void updateTargets(const std::vector<float>& newTargets);
```

**参数**:
- `newTargets`: 新的目标值数组

**功能**: 更新动画目标值，触发过渡动画。

### update
```cpp
void update(float deltaTime);
```

**参数**:
- `deltaTime`: 时间增量（秒）

**功能**: 更新动画状态，基于时间增量。

### getCurrentHeights
```cpp
const std::vector<float> getCurrentHeights() const;
```

**返回值**: 当前动画值数组

**功能**: 获取当前的动画值。

### setEasingFunction
```cpp
void setEasingFunction(std::function<float(float)> easingFunc);
```

**参数**:
- `easingFunc`: 新的缓动函数

**功能**: 设置动画缓动函数。

### setDuration
```cpp
void setDuration(float duration);
```

**参数**:
- `duration`: 动画持续时间（秒）

**功能**: 设置动画持续时间。

### isAnimating
```cpp
bool isAnimating() const;
```

**返回值**:
- `true`: 动画正在进行中
- `false`: 动画已结束

**功能**: 检查是否有动画正在进行。

### reset
```cpp
void reset();
```

**功能**: 重置所有动画值到零。

## SimpleSmoothTransition 类

简单平滑过渡动画类，使用简单的平滑算法。

### 构造函数
```cpp
SimpleSmoothTransition(int size, float smoothing = 0.15f);
```

**参数**:
- `size`: 动画值数量
- `smoothing`: 平滑因子（默认 0.15）

**功能**: 创建简单平滑过渡器。

### updateTargets
```cpp
void updateTargets(const std::vector<float>& newTargets);
```

**功能**: 更新目标值。

### update
```cpp
void update();
```

**功能**: 更新动画状态（无时间参数，基于平滑因子）。

### getCurrentValues
```cpp
const std::vector<float>& getCurrentValues() const;
```

**返回值**: 当前动画值数组的引用

**功能**: 获取当前动画值。

### setSmoothingFactor
```cpp
void setSmoothingFactor(float factor);
```

**参数**:
- `factor`: 新的平滑因子 (0.01-0.99)

**功能**: 设置平滑因子。

## 使用范例

### 基本初始化示例
```cpp
#include "Otter2D.h"

// 创建渲染器
Otter::Graphics2D::Renderer renderer;

// 初始化（使用 OtterWindow）
OtterWindow window(800, 600, L"My Window");
if (renderer.Initialize(&window)) {
    // 初始化成功
}

// 或者使用 HWND 初始化
HWND hwnd = GetActiveWindow();
if (renderer.Initialize(hwnd, 800, 600)) {
    // 初始化成功
}
```

### 基本绘图循环示例
```cpp
void RenderLoop() {
    if (renderer.BeginFrame()) {
        // 清除背景
        renderer.Clear(Otter::Graphics2D::Colors::LightBlue());
        
        // 绘制矩形
        renderer.FillRect(100, 100, 200, 150, Otter::Graphics2D::Colors::Red());
        renderer.DrawRect(100, 100, 200, 150, Otter::Graphics2D::Colors::DarkRed(), 2.0f);
        
        // 绘制文本
        renderer.DrawText(L"Hello Otter2D!", 120, 120, 160, 30, 
                         Otter::Graphics2D::Colors::White(), L"Arial", 16.0f);
        
        renderer.EndFrame();
    }
}
```

### 透明窗口示例
```cpp
// 启用透明模式
renderer.EnableTransparency(true, Otter::Graphics2D::Colors::Black());

void RenderTransparent() {
    if (renderer.BeginFrame()) {
        // 清除为完全透明
        renderer.ClearTransparent();
        
        // 绘制半透明图形
        D2D1_COLOR_F semiTransparent = Otter::Graphics2D::Colors::Red();
        semiTransparent.a = 0.5f;
        
        renderer.FillCircle(400, 300, 100, semiTransparent);
        
        renderer.EndFrame();
    }
}
```

### 动画示例
```cpp
// 创建动画过渡器
AdvancedSmoothTransition animator(5, EasingFunctions::easeOutCubic);

void UpdateAnimation(float deltaTime) {
    animator.update(deltaTime);
    auto heights = animator.getCurrentHeights();
    
    // 使用动画值绘制柱状图
    for (int i = 0; i < heights.size(); ++i) {
        float height = heights[i] * 200.0f; // 缩放动画值
        renderer.FillRect(100 + i * 60, 400 - height, 50, height, 
                         Otter::Graphics2D::Colors::Blue());
    }
}

// 触发动画
void StartAnimation() {
    std::vector<float> targets = {0.8f, 0.6f, 0.9f, 0.4f, 0.7f};
    animator.updateTargets(targets);
}
```

### 使用 DrawingContext 示例
```cpp
Otter::Graphics2D::DrawingContext dc(&renderer);

void DrawUI() {
    // 填充背景
    dc.FillBackground(Otter::Graphics2D::Colors::White());
    
    // 绘制边框
    dc.DrawBorder(2.0f, Otter::Graphics2D::Colors::DarkGray());
    
    // 绘制文本
    dc.Text(L"Welcome to Otter2D", 50, 50, Otter::Graphics2D::Colors::Black());
    
    // 绘制按钮
    dc.Button(200, 200, 120, 40, L"Click Me", 
              Otter::Graphics2D::Colors::LightBlue(),
              Otter::Graphics2D::Colors::DarkBlue());
}
```

## 实现原理

### Direct2D 集成
Otter2D 基于 Microsoft Direct2D API 构建，提供了硬件加速的 2D 图形渲染。Direct2D 与 DirectWrite 结合使用，提供了高质量的文本渲染功能。

### 资源缓存机制
Renderer 类实现了智能的资源缓存系统：
- **笔刷缓存**: 对相同颜色的笔刷进行缓存，避免重复创建
- **文本格式缓存**: 缓存常用字体配置，提高文本渲染性能
- **位图缓存**: 缓存已加载的位图，支持按需加载和卸载
- **文本布局缓存**: 缓存文本布局对象，优化重复文本渲染

### 透明窗口支持
通过 Windows 分层窗口技术和 Direct2D 的透明渲染支持，Otter2D 能够创建具有透明效果的 UI。透明模式使用 chroma key 技术，指定特定颜色为透明。

### 动画系统
Otter2D 提供了两种动画过渡器：
- **AdvancedSmoothTransition**: 基于时间和缓动函数的高级动画
- **SimpleSmoothTransition**: 基于平滑因子的简单动画

两者都支持多值同时动画，适合创建复杂的 UI 动画效果。

### 变换系统
Renderer 使用变换堆栈来管理绘图变换：
- 支持平移、旋转、缩放等基本变换
- 使用堆栈管理变换状态，支持嵌套变换
- 提供图层和裁剪区域支持

## 性能优化建议

1. **批量绘图操作**: 尽量在 BeginFrame/EndFrame 之间执行多个绘图操作
2. **重用资源**: 使用缓存机制，避免重复创建相同资源
3. **合理使用透明模式**: 透明模式会增加渲染开销，仅在需要时启用
4. **优化文本渲染**: 使用文本布局缓存，避免频繁创建文本格式
5. **适时清理缓存**: 定期清理不再使用的缓存资源
6. **使用合适的抗锯齿模式**: 根据场景选择合适的文本抗锯齿设置

## 常见问题解答

### Q: 为什么渲染器初始化失败？
A: 可能的原因包括：
- 窗口句柄无效
- DirectX 设备创建失败
- 系统不满足 Direct2D 要求

### Q: 如何实现窗口透明效果？
A: 使用 `EnableTransparency(true)` 启用透明模式，并确保绘制内容使用透明颜色。

### Q: 文本渲染质量不佳怎么办？
A: 尝试使用 `SetTextClearTypeAntialiasing()` 启用 ClearType 抗锯齿，或调整抗锯齿模式。

### Q: 如何提高渲染性能？
A: 使用资源缓存、批量绘图操作，并避免在渲染循环中创建新资源。

### Q: 支持哪些图像格式？
A: 支持常见的图像格式，包括 PNG、JPEG、BMP 等，具体取决于系统安装的 WIC 解码器。

## 插件依赖关系

Otter2D.h 依赖于以下插件：
- **Otter.h**: 核心窗口管理功能（必须）
- **OtterDX.h**: DirectX 基础功能（必须）

使用 Otter2D 前必须确保正确初始化 Otter 核心和 OtterDX 模块。