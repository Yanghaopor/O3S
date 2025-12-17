# Otter 框架开发手册

## Otter.h 核心库

### 枚举 (Enums)

#### `WindowStyle`

`WindowStyle` 枚举定义了窗口的不同样式，您可以在创建窗口时通过组合这些值来定制窗口的外观和行为。

```cpp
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
```

**成员说明:**

*   `WINDOWED`: 创建一个标准的、带有标题栏和边框的窗口。这是默认样式。
*   `FULLSCREEN`: 创建一个占据整个屏幕的窗口，没有边框和标题栏。
*   `BORDERLESS`: 创建一个没有边框和标题栏的窗口。通常用于自定义UI的应用程序。
*   `RESIZABLE`: 允许用户通过拖动窗口边框来调整窗口大小。
*   `ALWAYS_ON_TOP`: 使窗口始终保持在其他所有窗口的顶部。
*   `LAYERED`: 创建一个分层窗口，这对于实现透明或半透明效果是必需的。需要与 `SetOpacity` 或 `SetLayeredAttributes` 配合使用。
*   `TRANSPARENTS`: 创建一个透明窗口，鼠标事件会穿透窗口。这通常与 `EnableMousePenetration` 结合使用。
*   `NO_TASKBAR`: 窗口不会显示在Windows任务栏上。
*   `TOOL_WINDOW`: 创建一个工具窗口，通常具有较小的标题栏，并且不会显示在 `Alt+Tab` 的切换列表中。
*   `D2D_RENDER`: 指示窗口将使用 Direct2D进行渲染。这会影响窗口的创建和渲染方式。

**使用范例:**

```cpp
// 创建一个无边框、可调整大小的窗口
Otter::OtterWindow myWindow(800, 600, L"My Window", L"MyWindowClass", Otter::BORDERLESS | Otter::RESIZABLE);

// 创建一个始终置顶的工具窗口
Otter::OtterWindow toolWindow(300, 200, L"Tool", L"ToolWindowClass", Otter::TOOL_WINDOW | Otter::ALWAYS_ON_TOP);
```

#### `WindowShape`

`WindowShape` 枚举用于指定窗口的非矩形形状。这允许您创建更具视觉吸引力的自定义窗口。

```cpp
enum WindowShape {
    SHAPE_RECTANGLE = 0,    // 矩形
    SHAPE_ROUND_RECT = 1,   // 圆角矩形
    SHAPE_ELLIPSE = 2,      // 椭圆
    SHAPE_CUSTOM = 3        // 自定义形状
};
```

**成员说明:**

*   `SHAPE_RECTANGLE`: 标准的矩形窗口。这是默认形状。
*   `SHAPE_ROUND_RECT`: 创建一个带有圆角的矩形窗口。您可以通过 `SetWindowShape` 函数的 `cornerRadius` 参数来指定圆角的大小。
*   `SHAPE_ELLIPSE`: 创建一个椭圆形或圆形的窗口。
*   `SHAPE_CUSTOM`: 允许您通过提供一系列点来定义一个完全自定义的窗口形状。这需要使用 `SetCustomShape` 函数。

**使用范例:**

```cpp
// 创建一个圆角矩形窗口
Otter::OtterWindow roundWindow(500, 300, L"Round Window");
roundWindow.Create();
roundWindow.SetWindowShape(Otter::SHAPE_ROUND_RECT, 20); // 20像素的圆角半径
roundWindow.Show();

```cpp
// 创建一个椭圆形窗口
Otter::OtterWindow ellipseWindow(400, 400, L"Ellipse Window");
ellipseWindow.Create();
ellipseWindow.SetWindowShape(Otter::SHAPE_ELLIPSE);
ellipseWindow.Show();
```

### 结构体 (Structs)

#### `MouseEvent`

`MouseEvent` 结构体封装了与鼠标事件相关的所有信息。当您设置了鼠标回调函数后，每当发生鼠标事件（如移动、点击、滚轮滚动）时，您的回调函数都会收到一个 `MouseEvent` 对象。

```cpp
struct MouseEvent {
    int x, y;               // 鼠标坐标
    int button;             // 鼠标按键 (0=左键, 1=右键, 2=中键)
    bool pressed;           // 按下还是释放
    int wheelDelta;         // 滚轮增量
    bool doubleClick;       // 是否双击
    int clickCount;         // 点击次数
};
```

**成员说明:**

*   `x`, `y`: 鼠标光标在窗口客户区内的 `x` 和 `y` 坐标。
*   `button`: 指示哪个鼠标按键触发了事件。
    *   `0`: 鼠标左键
    *   `1`: 鼠标右键
    *   `2`: 鼠标中键
*   `pressed`: 一个布尔值，如果按键被按下，则为 `true`；如果按键被释放，则为 `false`。
*   `wheelDelta`: 表示鼠标滚轮的滚动增量。正值表示向前滚动（远离用户），负值表示向后滚动（朝向用户）。通常，一次滚轮滚动的增量是 `120` 的倍数。
*   `doubleClick`: 一个布尔值，如果该事件是鼠标双击事件的一部分，则为 `true`。
*   `clickCount`: 记录鼠标点击的次数。对于单击，值为 `1`；对于双击，值为 `2`；以此类推。

**使用范例:**

```cpp
void OnMouseEvent(const Otter::MouseEvent& event) {
    if (event.pressed) {
        if (event.button == 0) {
            std::wcout << L"Mouse left button pressed at (" << event.x << L", " << event.y << L")" << std::endl;
        }
        if (event.doubleClick) {
            std::wcout << L"Double click detected!" << std::endl;
        }
    } else {
        if (event.button == 0) {
            std::wcout << L"Mouse left button released at (" << event.x << L", " << event.y << L")" << std::endl;
        }
    }

    if (event.wheelDelta != 0) {
        std::wcout << L"Mouse wheel scrolled by " << event.wheelDelta << std::endl;
    }
}

// 在您的OtterWindow实例中设置回调
myWindow.SetMouseCallback(OnMouseEvent);
```

### OtterWindow 类

`OtterWindow` 是 Otter 框架的核心类，它封装了 Windows 窗口的创建、消息处理和渲染的所有复杂性。通过 `OtterWindow`，您可以轻松创建一个功能齐全的窗口，处理用户输入，自定义其外观，并集成自定义的绘图和更新逻辑。

#### 构造函数与析构函数

##### `OtterWindow::OtterWindow`

`OtterWindow` 的构造函数负责初始化一个窗口对象的基本属性，但**不会**实际创建窗口句柄。窗口的实际创建由 `Create()` 方法完成。

```cpp
OtterWindow(
    int wide, 
    int tall, 
    const std::wstring& title, 
    const std::wstring& className = L"", 
    int style = WINDOWED
);
```

**参数:**

*   `wide`: `int`
    窗口客户区的初始宽度（以像素为单位）。

*   `tall`: `int`
    窗口客户区的初始高度（以像素为单位）。

*   `title`: `const std::wstring&`
    窗口的标题，将显示在标题栏上。

*   `className`: `const std::wstring&` (可选)
    窗口类的名称。如果您需要创建多个具有相同属性的窗口，或者需要以特定方式标识窗口类，可以提供一个自定义名称。如果留空，Otter 将自动生成一个唯一的类名。

*   `style`: `int` (可选)
    一个或多个 `WindowStyle` 枚举值的组合，用于定义窗口的样式。默认为 `WINDOWED`（普通窗口）。

**使用范例:**

```cpp
// 创建一个 800x600 的标准窗口
Otter::OtterWindow mainWindow(800, 600, L"My Application");

// 创建一个 400x300 的无边框、始终置顶的窗口
Otter::OtterWindow popupWindow(400, 300, L"Popup", L"MyPopupClass", Otter::BORDERLESS | Otter::ALWAYS_ON_TOP);
```

##### `OtterWindow::~OtterWindow`

`OtterWindow` 的析构函数。当 `OtterWindow` 对象被销毁时，它会自动清理所有相关的资源，包括关闭窗口句柄、释放图标和自定义区域等。

```cpp
~OtterWindow();
```

**实现原理:**

析构函数会调用 `DestroyWindow` 来销毁窗口（如果它仍然存在），并释放通过 `CreatePolygonRgn` 或 `CreateRoundRectRgn` 创建的任何自定义窗口区域 (`HRGN`)，以及通过 `LoadIcon` 或类似函数加载的图标资源 (`HICON`)。这确保了在对象生命周期结束时不会发生资源泄漏。

**使用说明:**

您通常不需要手动调用析构函数。当 `OtterWindow` 对象超出其作用域（例如，在函数结束时）或被 `delete` 时，析构函数会自动被调用。

```cpp
void CreateWindowScope() {
    Otter::OtterWindow myWindow(500, 500, L"Scoped Window");
    myWindow.Create();
    myWindow.Show();
    // ... 运行消息循环 ...

} // myWindow 在这里超出作用域，其析构函数被调用，窗口被销毁
```

#### 窗口生命周期

##### `OtterWindow::Create`

`Create` 方法是 `OtterWindow` 工作流程中的关键一步。它负责在 Windows 中实际注册窗口类并创建窗口句柄 (`HWND`)。只有在成功调用此方法后，窗口才真正存在，并可以被显示或操作。

```cpp
bool Create();
```

**返回值:**

*   `bool`: 如果窗口创建成功，则返回 `true`。如果失败（例如，窗口类注册失败或 `CreateWindowEx` 调用失败），则返回 `false`。

**实现原理:**

1.  **注册窗口类**: `Create` 首先会检查具有指定类名的窗口类是否已被注册。如果没有，它将填充一个 `WNDCLASSEX` 结构体，设置窗口过程（`WindowProc`）、实例句柄、背景画刷、图标和光标。然后，它调用 `RegisterClassEx` 来注册这个窗口类。
2.  **创建窗口**: 注册窗口类后，`Create` 会调用 `CreateWindowEx`。它会传递在构造函数中设置的样式、标题、大小和位置信息。`CreateWindowEx` 返回的窗口句柄 (`HWND`) 会被存储在 `OtterWindow` 实例中。
3.  **关联指针**: 为了在静态的 `WindowProc` 中能够访问到非静态的 `OtterWindow` 成员（如回调函数），`Create` 会使用 `SetWindowLongPtr` 将 `this` 指针（指向当前的 `OtterWindow` 实例）与新创建的窗口关联起来。这使得 `WindowProc` 可以在收到窗口消息时，将消息路由到正确的 `OtterWindow` 实例进行处理。

**使用范例:**

```cpp
Otter::OtterWindow myWindow(800, 600, L"My App");

if (myWindow.Create()) {
    // 窗口创建成功，现在可以显示它了
    myWindow.Show();
} else {
    // 处理错误
    MessageBox(nullptr, L"Window Creation Failed!", L"Error", MB_OK | MB_ICONERROR);
}
```

##### `OtterWindow::Show`

`Show` 方法使窗口在屏幕上可见。

```cpp
void Show(bool maximize = false);
```

**参数:**

*   `maximize`: `bool` (可选)
    如果为 `true`，窗口将以最大化状态显示。默认为 `false`，即以正常大小显示。

**实现原理:**

此方法在内部调用 Windows API 函数 `ShowWindow`。它传递窗口句柄 (`m_hwnd`) 和一个命令标志（`SW_SHOWMAXIMIZED` 用于最大化，`SW_SHOWNORMAL` 用于正常显示）。

**使用范例:**

```cpp
// 创建并以正常大小显示窗口
myWindow.Create();
myWindow.Show();

// 创建并以最大化状态显示窗口
myWindow.Create();
myWindow.Show(true);
```

##### `OtterWindow::Hide`

`Hide` 方法将窗口从屏幕上隐藏起来。被隐藏的窗口仍然存在，并且可以继续在后台处理消息，但用户无法看到它。

```cpp
void Hide();
```

**实现原理:**

此方法在内部调用 `ShowWindow(m_hwnd, SW_HIDE)`。

**使用范例:**

```cpp
// 隐藏窗口
myWindow.Hide();

// ... 执行一些操作后 ...

// 再次显示窗口
myWindow.Show();
```

##### `OtterWindow::RunMessageLoop`

`RunMessageLoop` 启动并管理应用程序的主消息循环。这是一个阻塞调用，它会持续从线程的消息队列中检索消息，并将其分派给相应的窗口过程进行处理。应用程序的大部分生命周期都在这个循环中度过。只有当 `WM_QUIT` 消息出现时，循环才会终止。

```cpp
void RunMessageLoop(bool blocking = true);
```

**参数:**

*   `blocking`: `bool` (可选)
    *   如果为 `true`（默认值），`RunMessageLoop` 将进入一个标准的 `while (GetMessage(...))` 循环。这个循环会一直运行，直到 `GetMessage` 返回 `0`（表示收到 `WM_QUIT` 消息），因此会“阻塞”调用线程的执行。
    *   如果为 `false`，`RunMessageLoop` 将使用 `while (PeekMessage(...))` 的非阻塞形式。这意味着它会检查消息队列，处理所有待处理的消息，然后立即返回，而不会等待新消息的到来。这对于需要将 Otter 窗口集成到现有游戏循环或其他自定义循环中的情况非常有用。

**实现原理:**

*   **阻塞模式**: 使用 `GetMessage`，如果消息队列中没有消息，它会使线程休眠，直到有消息可用。这是一种高效的方式，可以避免在没有事件发生时消耗CPU资源。
*   **非阻塞模式**: 使用 `PeekMessage` 和 `PM_REMOVE` 标志，它会立即检查消息队列。如果有消息，就处理它；如果没有，就继续执行循环的下一次迭代。这允许您在处理窗口消息的同时，执行自己的更新和渲染逻辑。

**使用范例:**

**标准阻塞用法:**

```cpp
int main() {
    Otter::OtterWindow window(1024, 768, L"My Application");
    if (!window.Create()) return 1;

    window.Show();
    window.RunMessageLoop(); // 程序将在这里循环，直到窗口关闭

    return 0;
}
```

**非阻塞用法 (集成到游戏循环):**

```cpp
// 伪代码
GameEngine engine;
Otter::OtterWindow gameWindow(1280, 720, L"My Game");
gameWindow.Create();
gameWindow.Show();

while (engine.IsRunning()) {
    // 处理所有待处理的窗口消息
    gameWindow.RunMessageLoop(false);

    // 更新游戏逻辑
    engine.Update();

    // 渲染游戏场景
    engine.Render();
}
```

#### `KeyCallback`

当发生键盘事件时（按下或释放按键），将调用 `KeyCallback`。

```cpp
using KeyCallback = std::function<void(const KeyEvent&)>;
```

**参数:**

*   `event`: 一个对 `KeyEvent` 结构体的常量引用，包含了关于键盘事件的详细信息。

**使用范例:**

```cpp
// (在KeyEvent文档中已提供，此处为简洁起见省略)
void OnKeyEvent(const Otter::KeyEvent& event) {
    // ... 处理键盘事件 ...
}

myWindow.SetKeyCallback(OnKeyEvent);
```

#### `WindowCallback`

当窗口的状态发生改变时（例如大小调整、移动、焦点变化），将调用 `WindowCallback`。

```cpp
using WindowCallback = std::function<void(const WindowEvent&)>;
```

**参数:**

*   `event`: 一个对 `WindowEvent` 结构体的常量引用，包含了关于窗口事件的详细信息。

**使用范例:**

```cpp
// (在WindowEvent文档中已提供，此处为简洁起见省略)
void OnWindowEvent(const Otter::WindowEvent& event) {
    // ... 处理窗口事件 ...
}

myWindow.SetWindowCallback(OnWindowEvent);
```

#### `UpdateCallback`

`UpdateCallback` 在主消息循环的每一帧都会被调用。这对于实现动画、游戏逻辑、物理模拟或任何需要随时间推移而持续更新的功能至关重要。

```cpp
using UpdateCallback = std::function<void(double deltaTime)>;
```

**参数:**

*   `deltaTime`: 一个 `double` 值，表示自上次调用 `UpdateCallback` 以来所经过的时间（以秒为单位）。使用 `deltaTime` 可以确保您的动画和移动在不同帧率的计算机上表现一致。

**使用范例:**

```cpp
float objectX = 100.0f;
float speed = 50.0f; // 每秒50个像素

void OnUpdate(double deltaTime) {
    // 根据经过的时间移动对象
    objectX += speed * static_cast<float>(deltaTime);

    // 请求重绘以显示对象的移动
    myWindow.RequestRedraw();
}

myWindow.SetUpdateCallback(OnUpdate);
```

#### `FocusCallback`

当窗口获得或失去键盘焦点时，将调用 `FocusCallback`。

```cpp
using FocusCallback = std::function<void(bool gainedFocus)>;
```

**参数:**

*   `gainedFocus`: 一个布尔值。如果窗口获得了焦点，则为 `true`；如果窗口失去了焦点，则为 `false`。

**使用范例:**

```cpp
void OnFocusChange(bool gainedFocus) {
    if (gainedFocus) {
        std::wcout << L"Window is now active!" << std::endl;
        // 例如：恢复游戏
    } else {
        std::wcout << L"Window is now inactive." << std::endl;
        // 例如：暂停游戏
    }
}

myWindow.SetFocusCallback(OnFocusChange);
```

#### `ChildWindowCallback`

`ChildWindowCallback` 允许您为通过 `CreateChildWindow` 创建的子窗口提供一个自定义的消息处理过程。这对于响应特定于子控件的事件（例如按钮点击）非常有用。

```cpp
using ChildWindowCallback = std::function<bool(HWND childHwnd, UINT msg, WPARAM wParam, LPARAM lParam)>;
```

**参数:**

*   `childHwnd`: 接收消息的子窗口的句柄。
*   `msg`: 窗口消息的代码 (e.g., `WM_COMMAND`, `WM_NOTIFY`).
*   `wParam`: 消息的第一个参数。
*   `lParam`: 消息的第二个参数。

**返回值:**

*   如果您的回调函数处理了该消息，则应返回 `true`。这将阻止消息被传递给默认的窗口过程。
*   如果您希望默认的窗口过程继续处理该消息，则应返回 `false`。

**使用范例:**

```cpp
// 为ID为101的按钮子窗口设置回调
myWindow.CreateChildWindow(101, L"BUTTON", L"Click Me", 10, 10, 100, 30);

myWindow.SetChildWindowCallback(101, [](HWND childHwnd, UINT msg, WPARAM wParam, LPARAM lParam) -> bool {
    if (msg == WM_COMMAND) {
        if (HIWORD(wParam) == BN_CLICKED) {
            MessageBox(nullptr, L"Button was clicked!", L"Info", MB_OK);
            return true; // 消息已处理
        }
    }
    return false; // 传递给默认过程
});
```

#### `CloseCallback`

当用户尝试关闭窗口时（例如，通过点击标题栏的关闭按钮），将调用 `CloseCallback`。这个回调让您有机会在窗口关闭前进行确认或执行清理操作。

```cpp
using CloseCallback = std::function<bool()>;
```

**返回值:**

*   返回 `true` 以允许窗口关闭。
*   返回 `false` 以阻止窗口关闭。

**使用范例:**

```cpp
bool OnWindowClose() {
    int result = MessageBox(
        myWindow.GetHwnd(),
        L"Are you sure you want to quit?",
        L"Confirm Exit",
        MB_YESNO | MB_ICONQUESTION
    );

    return result == IDYES; // 如果用户点击“是”，则返回true
}

myWindow.SetCloseCallback(OnWindowClose);
```

#### `TextInputCallback`

当用户输入文本字符时，将调用 `TextInputCallback`。这与 `KeyCallback` 不同，`TextInputCallback` 提供的是最终的字符，已经处理了 Shift 键和输入法（IME）的转换。

```cpp
using TextInputCallback = std::function<void(const std::wstring& text)>;
```

**参数:**

*   `text`: 一个 `std::wstring`，包含了用户输入的文本。

**使用范例:**

```cpp
std::wstring userInput;

void OnTextInput(const std::wstring& text) {
    userInput += text;
    std::wcout << L"Current input: " << userInput << std::endl;
}

myWindow.SetTextInputCallback(OnTextInput);
```

#### `IMECompositionCallback`

当用户使用输入法（IME）输入时，`IMECompositionCallback` 会被调用，以提供当前的组合字符串（即用户正在输入但尚未确认的文本）。

```cpp
using IMECompositionCallback = std::function<void(const std::wstring& composition, int cursorPos)>;
```

**参数:**

*   `composition`: 一个 `std::wstring`，表示当前在 IME 中组合的字符串。
*   `cursorPos`: 组合字符串中光标的位置。

**使用说明:**

要接收 IME 事件，您必须首先通过 `EnableIME(true)` 启用 IME 支持。然后，您可以设置此回调来显示 IME 组合过程，例如在文本框中以下划线显示预编辑的文本。

**使用范例:**

```cpp
myWindow.EnableIME(true);

myWindow.SetIMECompositionCallback([](const std::wstring& composition, int cursorPos) {
    // 在UI中显示组合字符串，例如，在光标位置处
    std::wcout << L"IME Composition: " << composition << L" (Cursor at " << cursorPos << L")" << std::endl;
});
```

#### 高级窗口控制

##### `OtterWindow::EnableBorderlessGlass`

启用 DWM 全透明玻璃效果。这是实现现代透明窗口的推荐方式。

```cpp
void EnableBorderlessGlass();
```

**功能说明:**
调用 `DwmExtendFrameIntoClientArea` 将窗口框架扩展到整个客户区。配合 `BORDERLESS` 样式使用，可以实现支持 Alpha 通道混合的完美透明背景，且不会像 `ColorKey` 那样导致半透明像素丢失。

**使用范例:**
```cpp
// 1. 创建无边框窗口
Otter::OtterWindow win(800, 600, L"Glass", L"GlassClass", Otter::BORDERLESS);
win.Create();

// 2. 启用玻璃效果
win.EnableBorderlessGlass();

// 3. 在渲染器中清除为完全透明
// renderer->Clear(D2D1::ColorF(0, 0, 0, 0));
```

##### `OtterWindow::SetMousePenetrationRegion`

设置自定义的鼠标穿透区域。

```cpp
void SetMousePenetrationRegion(HRGN region);
```

**参数:**
*   `region`: 一个 Windows 区域句柄 (`HRGN`)。鼠标在落入此区域**之外**的地方时将穿透窗口（即点击下层窗口）。

**注意:**
此方法用于精细控制鼠标交互区域。如果您需要全窗口穿透（除了子控件），通常结合 `WM_NCHITTEST` 返回 `HTTRANSPARENT` 使用即可，无需手动设置复杂的 Region。

#### `IconResource`

`IconResource` 结构体用于存储窗口的图标句柄。OtterWindow 类内部使用此结构来管理与窗口关联的不同大小的图标。

```cpp
struct IconResource {
    HICON smallIcon;        // 小图标 (16x16)
    HICON largeIcon;        // 大图标 (32x32)
    HICON appIcon;          // 应用程序图标
};
```

**成员说明:**

*   `smallIcon`: 一个 `HICON` 句柄，指向窗口的小图标（通常为 16x16 像素）。这个图标显示在窗口的标题栏和任务栏中。
*   `largeIcon`: 一个 `HICON` 句柄，指向窗口的大图标（通常为 32x32 像素）。这个图标在 `Alt+Tab` 切换窗口时显示。
*   `appIcon`: 一个 `HICON` 句柄，通常指向应用程序的主图标。

**使用说明:**

您通常不需要直接与 `IconResource` 结构体交互。相反，您应该使用 `OtterWindow` 类提供的 `SetIcon`、`SetIconFromFile` 和 `SetIconFromResource` 方法来设置窗口的图标。这些方法会自动为您管理 `IconResource` 结构体。

**使用范例:**

```cpp
// 从文件设置图标，OtterWindow将自动管理IconResource
myWindow.SetIconFromFile(L"path/to/my_icon.ico");

// 从资源设置图标
myWindow.SetIconFromResource(IDI_MYICON);
```

#### `WindowShapeDesc`

`WindowShapeDesc` 结构体用于详细描述窗口的形状。`OtterWindow` 类在内部使用此结构来存储和应用窗口的形状设置。

```cpp
struct WindowShapeDesc {
    WindowShape type;               // 形状类型
    int cornerRadius;               // 圆角半径（仅对圆角矩形有效）
    std::vector<POINT> points;      // 自定义形状的点集
    HRGN customRegion;              // 自定义区域句柄
};
```

**成员说明:**

*   `type`: 一个 `WindowShape` 枚举值，指定窗口的形状类型（例如，`SHAPE_RECTANGLE`、`SHAPE_ROUND_RECT` 等）。
*   `cornerRadius`: 当 `type` 为 `SHAPE_ROUND_RECT` 时，此成员指定圆角的半径（以像素为单位）。
*   `points`: 当 `type` 为 `SHAPE_CUSTOM` 时，此 `std::vector<POINT>` 存储了定义自定义形状的顶点坐标。
*   `customRegion`: 一个 `HRGN` (region handle)，表示由 `points` 或其他方式创建的自定义窗口区域。`OtterWindow` 内部使用它来设置窗口的最终形状。

**使用说明:**

与 `IconResource` 类似，您通常不需要直接操作 `WindowShapeDesc` 的成员。您应该使用 `OtterWindow` 类提供的 `SetWindowShape` 和 `SetCustomShape` 方法来设置窗口的形状。这些方法会为您正确地填充和应用 `WindowShapeDesc` 结构。

**使用范例:**

```cpp
// 设置窗口为圆角矩形，OtterWindow将更新其内部的WindowShapeDesc
myWindow.SetWindowShape(Otter::SHAPE_ROUND_RECT, 25);

// 设置自定义形状
std::vector<POINT> starShape = { {100, 10}, {40, 198}, {190, 78}, {10, 78}, {160, 198} };
myWindow.SetCustomShape(starShape);
```

#### `LayeredWindowAttributes`

`LayeredWindowAttributes` 结构体用于配置分层窗口的透明效果。当您启用分层窗口样式（`LAYERED`）后，可以使用此结构来控制窗口的不透明度或设置一个“透明色”。

```cpp
struct LayeredWindowAttributes {
    BYTE opacity;           // 不透明度 (0-255)
    COLORREF colorKey;      // 颜色键
    DWORD flags;            // 标志位
};
```

**成员说明:**

*   `opacity`: 指定窗口的整体不透明度。值的范围从 `0`（完全透明）到 `255`（完全不透明）。
*   `colorKey`: 一个 `COLORREF` 值，指定将被视为透明的颜色。绘制在该窗口上且颜色与 `colorKey` 完全匹配的所有像素都将不可见。这对于创建非矩形但不需要alpha混合的窗口很有用。
*   `flags`: 一个 `DWORD` 标志，用于指定 `opacity` 和 `colorKey` 成员的使用方式。可以是以下值之一：
    *   `LWA_ALPHA`: 仅使用 `opacity` 成员来设置窗口的整体不透明度。
    *   `LWA_COLORKEY`: 仅使用 `colorKey` 成员来使特定颜色透明。
    *   `LWA_ALPHA | LWA_COLORKEY`: 同时使用 `opacity` 和 `colorKey`。

**使用说明:**

要使用分层窗口属性，您必须首先通过 `EnableLayeredWindow(true)` 或在创建窗口时包含 `LAYERED` 样式来启用分层窗口。然后，您可以使用 `SetLayeredAttributes` 方法来应用这些属性。

**使用范例:**

```cpp
// 启用分层窗口
myWindow.EnableLayeredWindow(true);

// 将窗口设置为半透明（50%不透明度）
myWindow.SetLayeredAttributes(128); // 默认使用 LWA_ALPHA

// 将窗口的品红色部分设置为透明
myWindow.SetLayeredAttributes(0, RGB(255, 0, 255), LWA_COLORKEY);
```

#### `ChildWindowInfo`

`ChildWindowInfo` 结构体用于保存有关由 `OtterWindow` 管理的子窗口的基本信息。`OtterWindow` 内部使用一个 `std::map` 来存储这些结构，以便跟踪和管理其子窗口。

```cpp
struct ChildWindowInfo {
    HWND hwnd;              // 窗口句柄
    std::wstring className; // 窗口类名
    std::wstring title;     // 窗口标题
    int id;                 // 子窗口ID
};
```

**成员说明:**

*   `hwnd`: 子窗口的窗口句柄 (`HWND`)。
*   `className`: 创建子窗口时使用的窗口类名。
*   `title`: 子窗口的标题文本。
*   `id`: 您在创建子窗口时为其分配的唯一整数ID。这个ID用于后续操作，如销毁窗口或为其设置回调。

**使用说明:**

这是一个主要供 `OtterWindow` 内部使用的辅助结构。您可以通过 `CreateChildWindow` 方法创建子窗口，并通过 `DestroyChildWindow` 或 `SetChildWindowCallback` 等方法使用您提供的ID来与子窗口交互。您通常不需要直接创建或修改 `ChildWindowInfo` 的实例。

**使用范例:**

```cpp
// 创建一个子窗口，OtterWindow会在内部创建一个ChildWindowInfo来跟踪它
HWND childHwnd = myWindow.CreateChildWindow(
    101,                // 子窗口ID
    L"BUTTON",           // 预定义的按钮类
    L"Click Me",         // 按钮标题
    10, 10, 100, 30      // 位置和大小
);

// 稍后，您可以使用ID来销毁它
if (childHwnd) {
    myWindow.DestroyChildWindow(101);
}
```

### 回调函数 (Callbacks)

Otter 框架广泛使用回调函数来处理异步事件，例如用户输入、窗口状态更改和自定义绘图。您可以通过 `OtterWindow` 的 `Set...Callback` 方法来注册您的回调函数。所有的回调都是通过 `std::function` 定义的，这提供了很大的灵活性，允许您使用普通函数、成员函数、lambda 表达式等。

#### `DrawCallback`

当窗口需要重绘时，将调用 `DrawCallback`。这通常发生在窗口首次显示、大小改变或您明确调用 `RequestRedraw()` 时。

```cpp
using DrawCallback = std::function<void(HDC hdc)>;
```

**参数:**

*   `hdc`: 一个设备上下文句柄 (`HDC`)。您可以使用这个句柄和 GDI 函数在窗口上进行绘图。

**使用范例:**

```cpp
void MyDrawFunction(HDC hdc) {
    // 使用GDI在窗口上绘制一个红色的矩形
    RECT clientRect;
    GetClientRect(myWindow.GetHwnd(), &clientRect);
    HBRUSH redBrush = CreateSolidBrush(RGB(255, 0, 0));
    FillRect(hdc, &clientRect, redBrush);
    DeleteObject(redBrush);
}

// 注册绘图回调
myWindow.SetDrawCallback(MyDrawFunction);
```

#### `MouseCallback`

当发生鼠标事件时（例如移动、点击、滚轮滚动），将调用 `MouseCallback`。

```cpp
using MouseCallback = std::function<void(const MouseEvent&)>;
```

**参数:**

*   `event`: 一个对 `MouseEvent` 结构体的常量引用，包含了关于鼠标事件的详细信息。

**使用范例:**

```cpp
// (在MouseEvent文档中已提供，此处为简洁起见省略)
void OnMouseEvent(const Otter::MouseEvent& event) {
    // ... 处理鼠标事件 ...
}

myWindow.SetMouseCallback(OnMouseEvent);
```