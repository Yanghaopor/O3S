# OtterNode.h 开发手册

## 概述

OtterNode.h 是 Otter 框架的节点系统插件，提供了基于节点的场景图管理系统。它构建在 Otter2D.h 之上，支持节点层级关系、变换系统、碰撞检测、渲染组件和自定义数据管理。

### 插件依赖关系

- **核心依赖**: Otter.h (必须)
- **图形依赖**: Otter2D.h (必须)
- **功能扩展**: 可与其他插件配合使用

### 环境要求

- **开发环境**: Visual Studio 2022
- **C++标准**: C++17
- **NuGet包**: 
  - Microsoft.Web.WebView2
  - Microsoft.Windows.ImplementationLibrary  
  - WebView2.Runtime.X64

## 命名空间结构

OtterNode.h 在以下命名空间中定义：
```cpp
namespace Otter {
    namespace Graphics2D {
        namespace NodeSystem {
            // 节点系统实现
        }
    }
}
```

## 核心枚举类型

### CollisionShape 枚举

定义碰撞检测的形状类型：

```cpp
enum class CollisionShape {
    None,       // 无碰撞检测
    Rectangle,  // 矩形碰撞
    Circle,     // 圆形碰撞
    Ellipse,    // 椭圆碰撞
    Polygon,    // 多边形碰撞
    Custom      // 自定义碰撞形状
};
```

**使用说明**:
- `None`: 禁用碰撞检测，适用于UI元素或背景节点
- `Rectangle`: 使用轴对齐包围盒(AABB)进行碰撞检测
- `Circle`: 使用圆形边界进行碰撞检测
- `Ellipse`: 使用椭圆边界进行碰撞检测
- `Polygon`: 使用多边形顶点进行碰撞检测
- `Custom`: 自定义碰撞形状，需要手动设置碰撞点

## 核心结构体

### CollisionInfo 结构体

存储碰撞检测的详细信息：

```cpp
struct CollisionInfo {
    Node* otherNode;          // 碰撞的另一个节点
    D2D1_RECT_F intersection; // 相交区域
    D2D1_POINT_2F normal;     // 碰撞法线方向
    float penetration;        // 穿透深度
    bool trigger;             // 是否为触发器碰撞
};
```

**成员说明**:
- `otherNode`: 指向发生碰撞的另一个节点的指针
- `intersection`: 两个节点相交的矩形区域
- `normal`: 碰撞的法线方向，指示碰撞发生的方向
- `penetration`: 穿透深度，表示两个节点重叠的程度
- `trigger`: 如果为true，表示这是一个触发器碰撞，不会产生物理响应

## Any 类型容器

### Any 类

提供类型安全的通用数据容器：

```cpp
class Any {
public:
    Any();                                   // 默认构造函数
    template<typename T> Any(const T& value); // 类型化构造函数
    Any(const Any& other);                   // 拷贝构造函数
    Any(Any&& other) noexcept;               // 移动构造函数
    ~Any();                                  // 析构函数

    // 赋值运算符
    Any& operator=(const Any& other);
    Any& operator=(Any&& other) noexcept;
    template<typename T> Any& operator=(const T& value);
    template<typename T> Any& operator=(T&& value);

    bool has_value() const;                  // 检查是否包含值
    const std::type_info& type() const;      // 获取存储值的类型信息

    template<typename T> T* cast();          // 类型转换（非const）
    template<typename T> const T* cast() const; // 类型转换（const）
};
```

**使用范例**:
```cpp
// 存储各种类型的数据
Any anyInt = 42;
Any anyString = std::string("Hello");
Any anyVector = std::vector<int>{1, 2, 3};

// 检索数据
if (anyInt.has_value()) {
    if (auto* value = anyInt.cast<int>()) {
        std::cout << "Integer value: " << *value << std::endl;
    }
}
```

**实现原理**:
Any 类使用类型擦除技术，通过内部模板类 Holder 存储任意类型的数据，同时保持类型安全。

## Node 基类

### Node 类概述

Node 类是节点系统的核心基类，提供以下功能：
- 变换系统（位置、旋转、缩放、锚点）
- 层级关系管理（父子节点）
- 碰撞检测系统
- 渲染组件管理
- 自定义数据存储
- 更新和碰撞回调

### 构造函数

```cpp
Node(const std::wstring& name = L"Node")
```

**参数说明**:
- `name`: 节点的名称，用于标识和查找

**默认属性**:
- 位置: (0, 0)
- 缩放: (1, 1)  
- 旋转: 0度
- 锚点: (0.5, 0.5) - 中心锚点
- 尺寸: (100, 100)
- 碰撞形状: Rectangle
- 可见性: true
- 激活状态: true
- 静态标志: false
- 触发器: false

### 变换方法

#### 位置控制

```cpp
void SetPosition(float x, float y);
void SetPosition(const D2D1_POINT_2F& pos);
void Translate(float dx, float dy);
D2D1_POINT_2F GetPosition() const;
```

**使用说明**:
- `SetPosition`: 设置节点的绝对位置
- `Translate`: 相对移动节点
- 位置变换会影响所有子节点

#### 缩放控制

```cpp
void SetScale(float sx, float sy);
void SetScale(float uniformScale);
D2D1_POINT_2F GetScale() const;
```

**使用说明**:
- 支持非均匀缩放和均匀缩放
- 缩放围绕锚点进行
- 缩放会影响碰撞边界计算

#### 旋转控制

```cpp
void SetRotation(float degrees);
void Rotate(float degrees);
float GetRotation() const;
```

**使用说明**:
- 旋转角度以度为单位
- 旋转围绕锚点进行
- 旋转会影响碰撞边界计算

#### 锚点控制

```cpp
void SetPivot(float px, float py);
D2D1_POINT_2F GetPivot() const;
void SetBasisPoint(float BasisX, float BasisY);
```

**使用说明**:
- 锚点坐标范围为 (0,0) 到 (1,1)
- (0,0) 表示左上角，(1,1) 表示右下角
- `SetBasisPoint` 是 `SetPivot` 的别名

#### 尺寸控制

```cpp
void SetSize(float width, float height);
D2D1_SIZE_F GetSize() const;
D2D1_SIZE_F GetScaledSize() const;
```

**使用说明**:
- 设置节点的逻辑尺寸
- `GetScaledSize` 返回应用缩放后的实际尺寸

### 坐标转换方法

```cpp
D2D1_POINT_2F GetWorldPosition() const;
D2D1_POINT_2F LocalToWorld(const D2D1_POINT_2F& localPoint) const;
D2D1_POINT_2F WorldToLocal(const D2D1_POINT_2F& worldPoint) const;
```

**使用说明**:
- `GetWorldPosition`: 获取节点在世界坐标系中的位置（考虑父节点变换）
- `LocalToWorld`: 将本地坐标转换为世界坐标
- `WorldToLocal`: 将世界坐标转换为本地坐标

### 状态控制方法

```cpp
void SetVisible(bool visible);
bool IsVisible() const;

void SetActive(bool active);
bool IsActive() const;

void SetStatic(bool isStatic);
bool IsStatic() const;

void SetTag(const std::wstring& tag);
const std::wstring& GetTag() const;

void SetName(const std::wstring& name);
const std::wstring& GetName() const;
```

**使用说明**:
- `visible`: 控制节点是否渲染
- `active`: 控制节点是否参与更新和碰撞检测
- `static`: 标记为静态节点，优化碰撞检测
- `tag`: 用于节点分类和查找
- `name`: 节点的唯一标识符

### 碰撞检测系统

#### 碰撞形状设置

```cpp
void SetCollisionShape(CollisionShape shape);
void SetCollisionPoints(const std::vector<D2D1_POINT_2F>& points);
void SetTrigger(bool trigger);
bool IsTrigger() const;

const D2D1_RECT_F& GetBounds() const;
D2D1_RECT_F GetTransformedBounds() const;
```

**使用说明**:
- `SetCollisionShape`: 设置碰撞形状类型
- `SetCollisionPoints`: 设置多边形碰撞的点（仅对Polygon形状有效）
- `SetTrigger`: 设置是否为触发器（不会产生物理响应）
- `GetBounds`: 获取节点的边界矩形
- `GetTransformedBounds`: 获取应用变换后的边界

#### 碰撞检测方法

```cpp
bool CheckCollision(const Node& other) const;
std::vector<CollisionInfo> GetCollisions(const std::vector<Node*>& nodes) const;
```

**使用说明**:
- `CheckCollision`: 检查与另一个节点的碰撞
- `GetCollisions`: 检查与节点列表中所有节点的碰撞，返回碰撞信息

### 子节点管理

```cpp
void AddChild(std::unique_ptr<Node> child);
std::unique_ptr<Node> RemoveChild(Node* child);
Node* GetParent() const;
const std::vector<std::unique_ptr<Node>>& GetChildren() const;
```

**使用说明**:
- `AddChild`: 添加子节点，建立父子关系
- `RemoveChild`: 移除子节点，返回被移除节点的所有权
- 子节点会继承父节点的变换

### 组件查找方法

```cpp
template<typename T>
T* GetComponentInChildren() const;

template<typename T>
std::vector<T*> GetComponentsInChildren() const;
```

**使用说明**:
- `GetComponentInChildren`: 在子节点中查找指定类型的组件
- `GetComponentsInChildren`: 在子节点中查找所有指定类型的组件

### 渲染组件管理

```cpp
void AddRenderComponent(std::function<void(Renderer*, const Node&)> renderFunc);
void AddUIComponent(std::function<void(Renderer*, const Node&)> uiFunc);
```

**使用说明**:
- `AddRenderComponent`: 添加受变换影响的渲染组件
- `AddUIComponent`: 添加不受变换影响的UI渲染组件
- 渲染组件在节点的Render方法中被调用

### 渲染方法

```cpp
virtual void Render(Renderer* renderer) const;
```

**渲染流程**:
1. 检查节点是否可见和激活
2. 保存当前变换状态
3. 应用世界变换（位置、旋转、缩放、锚点）
4. 执行所有渲染组件
5. 递归渲染所有子节点
6. 恢复变换状态
7. 执行所有UI组件（不受变换影响）

### 更新和回调系统

```cpp
void SetUpdateFunction(std::function<void(Node*, double)> updateFunc);
void SetCollisionCallback(std::function<void(Node*, const CollisionInfo&)> collisionFunc);

virtual void Update(double deltaTime);
void OnCollision(const CollisionInfo& info);
```

**使用说明**:
- `SetUpdateFunction`: 设置每帧更新回调
- `SetCollisionCallback`: 设置碰撞回调
- `Update`: 执行更新逻辑，包括回调函数和子节点更新
- `OnCollision`: 触发碰撞回调

### 自定义数据管理

```cpp
template<typename T>
void SetCustomData(const std::wstring& key, const T& value);

template<typename T>
T GetCustomData(const std::wstring& key, const T& defaultValue = T()) const;

bool HasCustomData(const std::wstring& key) const;
```

**使用说明**:
- `SetCustomData`: 存储任意类型的自定义数据
- `GetCustomData`: 检索自定义数据，支持默认值
- `HasCustomData`: 检查是否存在指定键的数据

## Scene 场景管理类

### Scene 类概述

Scene 类管理整个节点场景，提供：
- 根节点管理
- 节点查找和查询
- 场景更新和渲染
- 碰撞检测管理
- 线程安全的节点操作

### 构造函数

```cpp
Scene();
```

### 节点管理方法

```cpp
void AddNode(std::unique_ptr<Node> node);
std::unique_ptr<Node> RemoveNode(Node* node);
void Clear();
```

**使用说明**:
- `AddNode`: 向场景添加根节点
- `RemoveNode`: 从场景移除节点
- `Clear`: 清空场景中的所有节点

### 场景更新和渲染

```cpp
void Update(double deltaTime);
void Render(Renderer* renderer) const;
```

**使用说明**:
- `Update`: 更新场景中所有激活的节点
- `Render`: 渲染场景中所有可见的节点

### 节点查找方法

```cpp
Node* FindNodeByName(const std::wstring& name) const;
std::vector<Node*> FindNodesWithTag(const std::wstring& tag) const;

template<typename T>
T* FindNodeOfType() const;

template<typename T>
std::vector<T*> FindNodesOfType() const;

const std::vector<Node*>& GetAllNodes() const;
```

**使用说明**:
- `FindNodeByName`: 按名称查找节点
- `FindNodesWithTag`: 按标签查找所有匹配的节点
- `FindNodeOfType`: 查找指定类型的第一个节点
- `FindNodesOfType`: 查找所有指定类型的节点
- `GetAllNodes`: 获取场景中的所有节点

### 碰撞检测

```cpp
void CheckCollisions(const std::vector<Node*>& nodes);
```

**使用说明**:
- 在场景更新时自动调用碰撞检测
- 使用优化的检测算法避免重复检测

## 具体节点类型

### SpriteNode 精灵节点

显示纹理或颜色的基本渲染节点：

```cpp
class SpriteNode : public Node {
public:
    SpriteNode(const std::wstring& name = L"Sprite");
    
    void SetTexture(const std::wstring& textureKey);
    void SetTint(const D2D1_COLOR_F& tint);
    void SetOpacity(float opacity);
};
```

**使用范例**:
```cpp
auto sprite = std::make_unique<SpriteNode>(L"Player");
sprite->SetTexture(L"player_texture");
sprite->SetTint(Colors::Red());
sprite->SetOpacity(0.8f);
sprite->SetPosition(100, 100);
```

### TextNode 文本节点

显示文本的UI节点：

```cpp
class TextNode : public Node {
public:
    TextNode(const std::wstring& name = L"Text");
    
    void SetText(const std::wstring& text);
    void SetFont(const std::wstring& fontFamily, float size);
    void SetColor(const D2D1_COLOR_F& color);
    void SetAlignment(DWRITE_TEXT_ALIGNMENT alignment);
};
```

**使用范例**:
```cpp
auto text = std::make_unique<TextNode>(L"ScoreText");
text->SetText(L"Score: 100");
text->SetFont(L"Arial", 24.0f);
text->SetColor(Colors::White());
text->SetAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
text->SetPosition(400, 50);
```

### AnimatedSpriteNode 动画精灵节点

支持帧动画的精灵节点：

```cpp
class AnimatedSpriteNode : public SpriteNode {
public:
    AnimatedSpriteNode(const std::wstring& name = L"AnimatedSprite");
    
    void SetAnimationFrames(const std::vector<std::wstring>& frames);
    void SetFrameDuration(float duration);
    void Play();
    void Stop();
    void SetLooping(bool looping);
    bool IsPlaying() const;
};
```

**使用范例**:
```cpp
auto animSprite = std::make_unique<AnimatedSpriteNode>(L"Explosion");
animSprite->SetAnimationFrames({
    L"explosion_frame1", 
    L"explosion_frame2", 
    L"explosion_frame3"
});
animSprite->SetFrameDuration(0.1f);
animSprite->SetLooping(false);
animSprite->Play();
```

### ButtonNode 按钮节点

交互式UI按钮节点：

```cpp
class ButtonNode : public Node {
public:
    ButtonNode(const std::wstring& name = L"Button");
    
    void SetText(const std::wstring& text);
    void SetColors(const D2D1_COLOR_F& normal, 
                  const D2D1_COLOR_F& hover, 
                  const D2D1_COLOR_F& pressed);
    void SetOnClick(std::function<void()> onClick);
    void ProcessMouseInput(int mouseX, int mouseY, bool mousePressed);
};
```

**使用范例**:
```cpp
auto button = std::make_unique<ButtonNode>(L"StartButton");
button->SetText(L"开始游戏");
button->SetColors(Colors::Blue(), Colors::LightBlue(), Colors::DarkBlue());
button->SetOnClick([]() {
    std::cout << "按钮被点击!" << std::endl;
});
button->SetPosition(300, 200);

// 在鼠标处理中调用
button->ProcessMouseInput(mouseX, mouseY, mousePressed);
```

## 辅助函数

### 节点创建辅助

```cpp
inline void SetCenterPivot(Node* node);

template<typename T>
std::unique_ptr<T> CreateCenteredNode(const std::wstring& name, float width, float height);
```

**使用说明**:
- `SetCenterPivot`: 快速设置节点中心锚点
- `CreateCenteredNode`: 创建具有中心锚点的指定类型节点

## 实现原理

### 变换系统原理

节点的变换系统采用以下矩阵变换顺序：
1. 平移到世界坐标
2. 应用旋转（围绕锚点）
3. 应用缩放
4. 平移回原点以补偿锚点偏移

这种顺序确保旋转和缩放围绕正确的锚点进行。

### 碰撞检测算法

1. **AABB粗略检测**: 首先使用轴对齐包围盒进行快速排除
2. **精确形状检测**: 根据具体形状类型进行精确检测
   - 矩形: AABB检测
   - 圆形: 距离检测
   - 多边形: 分离轴定理（简化版）
3. **碰撞响应**: 计算碰撞法线、穿透深度和相交区域

### 渲染组件架构

采用组件化渲染架构：
- **渲染组件**: 受节点变换影响，用于游戏对象渲染
- **UI组件**: 不受变换影响，用于界面元素渲染
- 组件通过std::function存储，支持lambda表达式

## 使用范例

### 完整场景创建范例

```cpp
#include "OtterNode.h"

using namespace Otter::Graphics2D::NodeSystem;

// 创建场景
Scene scene;

// 创建玩家精灵
auto player = std::make_unique<SpriteNode>(L"Player");
player->SetTexture(L"player_texture");
player->SetPosition(100, 100);
player->SetCollisionShape(CollisionShape::Rectangle);

// 创建敌人精灵  
auto enemy = std::make_unique<SpriteNode>(L"Enemy");
enemy->SetTexture(L"enemy_texture");
enemy->SetPosition(300, 100);
enemy->SetCollisionShape(CollisionShape::Circle);

// 创建UI文本
auto scoreText = std::make_unique<TextNode>(L"Score");
scoreText->SetText(L"Score: 0");
scoreText->SetPosition(10, 10);

// 创建按钮
auto restartButton = std::make_unique<ButtonNode>(L"Restart");
restartButton->SetText(L"重新开始");
restartButton->SetPosition(400, 300);
restartButton->SetOnClick([]() {
    // 重新开始游戏逻辑
});

// 添加到场景
scene.AddNode(std::move(player));
scene.AddNode(std::move(enemy));
scene.AddNode(std::move(scoreText));
scene.AddNode(std::move(restartButton));

// 游戏循环
while (gameRunning) {
    double deltaTime = GetDeltaTime();
    
    // 更新场景
    scene.Update(deltaTime);
    
    // 渲染场景
    scene.Update(deltaTime);
    
    // 处理输入
    restartButton->ProcessMouseInput(mouseX, mouseY, mousePressed);
}
```

### 自定义节点范例

```cpp
// 自定义健康条节点
class HealthBarNode : public Node {
private:
    float m_maxHealth;
    float m_currentHealth;
    
public:
    HealthBarNode(float maxHealth) 
        : Node(L"HealthBar"), m_maxHealth(maxHealth), m_currentHealth(maxHealth) {
        
        SetSize(100, 10);
        
        // 添加渲染组件
        AddRenderComponent([this](Renderer* renderer, const Node& node) {
            float healthRatio = m_currentHealth / m_maxHealth;
            
            // 绘制背景
            renderer->FillRect(0, 0, GetSize().width, GetSize().height, Colors::Gray());
            
            // 绘制健康条
            renderer->FillRect(0, 0, GetSize().width * healthRatio, 
                              GetSize().height, Colors::Red());
            
            // 绘制边框
            renderer->DrawRect(0, 0, GetSize().width, GetSize().height, Colors::Black());
        });
    }
    
    void SetHealth(float health) {
        m_currentHealth = std::clamp(health, 0.0f, m_maxHealth);
    }
};

// 使用自定义节点
auto healthBar = std::make_unique<HealthBarNode>(100.0f);
healthBar->SetPosition(50, 50);
healthBar->SetHealth(75.0f); // 设置当前健康值
```

## 性能优化建议

1. **使用静态节点**: 对不移动的节点设置 `SetStatic(true)`
2. **合理使用标签**: 使用标签进行批量节点操作
3. **避免深度嵌套**: 过深的节点层级会影响性能
4. **使用组件缓存**: 复用渲染组件和碰撞形状
5. **批量渲染**: 对相同材质的节点进行批量渲染

## 常见问题解答

### Q: 如何正确处理节点销毁？
A: 使用 `std::unique_ptr` 管理节点生命周期，通过 `RemoveNode` 或 `RemoveChild` 安全移除节点。

### Q: 碰撞检测不准确怎么办？
A: 检查碰撞形状设置，确保边界计算正确，对于复杂形状使用多边形碰撞。

### Q: 如何实现节点拖拽？
A: 在鼠标事件中更新节点位置，注意使用世界坐标到本地坐标的转换。

### Q: 如何优化大量节点的性能？
A: 使用空间分区技术，如四叉树或网格，对节点进行空间索引。

## 插件集成说明

OtterNode.h 作为 Otter2D.h 的插件，需要先初始化 Otter2D 渲染器：

```cpp
// 初始化Otter2D
Otter::Graphics2D::Renderer renderer;
renderer.Initialize(hwnd);

// 使用节点系统
Scene scene;
// ... 创建和配置节点

// 渲染
scene.Render(&renderer);
```

## 版本兼容性

- 与 Otter.h 核心库完全兼容
- 需要 Otter2D.h 版本 1.0+
- 支持 C++17 标准特性

## 总结

OtterNode.h 提供了强大的节点系统，支持复杂的游戏对象管理、变换系统、碰撞检测和渲染组件。通过合理的架构设计，可以轻松创建各种类型的游戏对象和UI元素。