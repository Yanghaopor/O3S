#pragma once
#include "Otter2D.h"

#include <map>
#include <string>
#include <memory>
#include <typeinfo>
#include <cassert>
#include <unordered_map>
#include <functional>
#include <vector>
#include <cmath>
#include <algorithm>

namespace Otter {
    namespace Graphics2D {

        namespace NodeSystem {

            // 前向声明
            class Node;

            // 碰撞形状枚举
            enum class CollisionShape {
                None,
                Rectangle,
                Circle,
                Ellipse,
                Polygon,
                Custom
            };

            // 碰撞信息
            struct CollisionInfo {
                Node* otherNode;
                D2D1_RECT_F intersection;
                D2D1_POINT_2F normal;
                float penetration;
                bool trigger;
            };

            // Any类型容器
            class Any {
            private:
                struct BaseHolder {
                    virtual ~BaseHolder() = default;
                    virtual const std::type_info& type() const = 0;
                    virtual BaseHolder* clone() const = 0;
                };

                template<typename T>
                struct Holder : BaseHolder {
                    T value;

                    Holder(const T& value) : value(value) {}
                    Holder(T&& value) : value(std::move(value)) {}

                    const std::type_info& type() const override {
                        return typeid(T);
                    }

                    BaseHolder* clone() const override {
                        return new Holder<T>(value);
                    }
                };

                BaseHolder* content;

            public:
                Any() : content(nullptr) {}

                template<typename T>
                Any(const T& value) : content(new Holder<T>(value)) {}

                template<typename T>
                Any(T&& value) : content(new Holder<typename std::decay<T>::type>(std::forward<T>(value))) {}

                Any(const Any& other) : content(other.content ? other.content->clone() : nullptr) {}

                Any(Any&& other) noexcept : content(other.content) {
                    other.content = nullptr;
                }

                ~Any() {
                    delete content;
                }

                Any& operator=(const Any& other) {
                    if (this != &other) {
                        delete content;
                        content = other.content ? other.content->clone() : nullptr;
                    }
                    return *this;
                }

                Any& operator=(Any&& other) noexcept {
                    if (this != &other) {
                        delete content;
                        content = other.content;
                        other.content = nullptr;
                    }
                    return *this;
                }

                template<typename T>
                Any& operator=(const T& value) {
                    delete content;
                    content = new Holder<T>(value);
                    return *this;
                }

                template<typename T>
                Any& operator=(T&& value) {
                    delete content;
                    content = new Holder<typename std::decay<T>::type>(std::forward<T>(value));
                    return *this;
                }

                bool has_value() const {
                    return content != nullptr;
                }

                const std::type_info& type() const {
                    return content ? content->type() : typeid(void);
                }

                template<typename T>
                T* cast() {
                    if (!content || content->type() != typeid(T)) {
                        return nullptr;
                    }
                    return &static_cast<Holder<T>*>(content)->value;
                }

                template<typename T>
                const T* cast() const {
                    if (!content || content->type() != typeid(T)) {
                        return nullptr;
                    }
                    return &static_cast<const Holder<T>*>(content)->value;
                }
            };

            // 节点基类
            class Node {
            protected:
                std::wstring m_tag;
                std::wstring m_name;
                bool m_visible;
                bool m_active;
                bool m_static;

                // 变换属性
                D2D1_POINT_2F m_position;
                D2D1_POINT_2F m_scale;
                float m_rotation; // 旋转角度
                D2D1_POINT_2F m_pivot; // 锚点 (0-1)

                // 碰撞检测相关
                D2D1_SIZE_F m_size;
                CollisionShape m_collisionShape;
                D2D1_RECT_F m_bounds;
                std::vector<D2D1_POINT_2F> m_collisionPoints;
                bool m_isTrigger;

                // 层级关系
                Node* m_parent;
                std::vector<std::unique_ptr<Node>> m_children;

                // 渲染组件
                std::vector<std::function<void(Renderer*, const Node&)>> m_renderComponents;
                std::vector<std::function<void(Renderer*, const Node&)>> m_uiComponents;

                // 更新和碰撞回调
                std::function<void(Node*, double)> m_updateFunction;
                std::function<void(Node*, const CollisionInfo&)> m_collisionCallback;

                // 自定义数据
                std::unordered_map<std::wstring, Any> m_customData;

            public:
                Node(const std::wstring& name = L"Node")
                    : m_name(name), m_tag(L"Untagged"), m_visible(true), m_active(true), m_static(false),
                    m_position({ 0, 0 }), m_scale({ 1, 1 }), m_rotation(0), m_pivot({ 0.5f, 0.5f }),
                    m_size({ 100, 100 }), m_collisionShape(CollisionShape::Rectangle),
                    m_bounds({ 0, 0, 100, 100 }), m_isTrigger(false), m_parent(nullptr) {
                    UpdateBounds();
                }

                virtual ~Node() = default;

                // 设置基点
                void SetBasisPoint(float BasisX, float BasisY) {
                    m_pivot = { BasisX, BasisY };
                }

                // 位置相关方法
                void SetPosition(float x, float y) {
                    m_position = { x, y };
                    UpdateTransformedBounds();
                    UpdateChildrenTransforms();
                }

                void SetPosition(const D2D1_POINT_2F& pos) {
                    m_position = pos;
                    UpdateBounds();
                    UpdateChildrenTransforms();
                }

                void Translate(float dx, float dy) {
                    m_position.x += dx;
                    m_position.y += dy;
                    UpdateBounds();
                    UpdateChildrenTransforms();
                }

                void SetScale(float sx, float sy) {
                    m_scale = { sx, sy };
                    UpdateTransformedBounds();
                    UpdateChildrenTransforms();
                }

                void SetScale(float uniformScale) {
                    m_scale = { uniformScale, uniformScale };
                    UpdateBounds();
                    UpdateChildrenTransforms();
                }

                void SetRotation(float degrees) {
                    m_rotation = degrees;
                    UpdateTransformedBounds();
                    UpdateChildrenTransforms();
                }

                void Rotate(float degrees) {
                    m_rotation += degrees;
                    UpdateBounds();
                    UpdateChildrenTransforms();
                }

                void SetPivot(float px, float py) {
                    m_pivot = { px, py };
                    UpdateBounds();
                }

                void SetSize(float width, float height) {
                    m_size = { width, height };
                    UpdateTransformedBounds();
                    UpdateChildrenTransforms();
                }

                // 获取变换属性
                D2D1_POINT_2F GetPosition() const { return m_position; }
                D2D1_POINT_2F GetScale() const { return m_scale; }
                float GetRotation() const { return m_rotation; }
                D2D1_POINT_2F GetPivot() const { return m_pivot; }
                D2D1_SIZE_F GetSize() const { return m_size; }

                // 世界坐标转换
                D2D1_POINT_2F GetWorldPosition() const {
                    if (m_parent) {
                        auto parentPos = m_parent->GetWorldPosition();
                        return { parentPos.x + m_position.x, parentPos.y + m_position.y };
                    }
                    return m_position;
                }

                D2D1_POINT_2F LocalToWorld(const D2D1_POINT_2F& localPoint) const {
                    auto worldPos = GetWorldPosition();
                    return { worldPos.x + localPoint.x, worldPos.y + localPoint.y };
                }

                D2D1_POINT_2F WorldToLocal(const D2D1_POINT_2F& worldPoint) const {
                    auto worldPos = GetWorldPosition();
                    return { worldPoint.x - worldPos.x, worldPoint.y - worldPos.y };
                }

                // 标签和名称
                void SetTag(const std::wstring& tag) { m_tag = tag; }
                const std::wstring& GetTag() const { return m_tag; }

                void SetName(const std::wstring& name) { m_name = name; }
                const std::wstring& GetName() const { return m_name; }

                // 状态控制
                void SetVisible(bool visible) { m_visible = visible; }
                bool IsVisible() const { return m_visible; }

                void SetActive(bool active) { m_active = active; }
                bool IsActive() const { return m_active; }

                void SetStatic(bool isStatic) { m_static = isStatic; }
                bool IsStatic() const { return m_static; }

                // 碰撞形状设置
                void SetCollisionShape(CollisionShape shape) {
                    m_collisionShape = shape;
                    UpdateBounds();
                }

                void SetCollisionPoints(const std::vector<D2D1_POINT_2F>& points) {
                    m_collisionPoints = points;
                    m_collisionShape = CollisionShape::Polygon;
                    UpdateBounds();
                }

                void SetTrigger(bool trigger) { m_isTrigger = trigger; }
                bool IsTrigger() const { return m_isTrigger; }

                const D2D1_RECT_F& GetBounds() const { return m_bounds; }

                // 碰撞检测
                bool CheckCollision(const Node& other) const {
                    if (!m_active || !other.m_active) return false;

                    // AABB 粗略检测
                    if (!CheckAABBCollision(m_bounds, other.m_bounds)) {
                        return false;
                    }

                    // 精确碰撞检测
                    switch (m_collisionShape) {
                    case CollisionShape::Rectangle:
                        return CheckRectangleCollision(other);
                    case CollisionShape::Circle:
                        return CheckCircleCollision(other);
                    case CollisionShape::Polygon:
                        return CheckPolygonCollision(other);
                    default:
                        return false;
                    }
                }

                std::vector<CollisionInfo> GetCollisions(const std::vector<Node*>& nodes) const {
                    std::vector<CollisionInfo> collisions;

                    for (auto* node : nodes) {
                        if (node != this && CheckCollision(*node)) {
                            CollisionInfo info;
                            info.otherNode = node;
                            info.trigger = m_isTrigger || node->m_isTrigger;
                            // 计算碰撞细节
                            CalculateCollisionDetails(*node, info);
                            collisions.push_back(info);
                        }
                    }

                    return collisions;
                }

                // 子节点管理
                void AddChild(std::unique_ptr<Node> child) {
                    if (child) {
                        child->m_parent = this;
                        m_children.push_back(std::move(child));
                    }
                }

                std::unique_ptr<Node> RemoveChild(Node* child) {
                    for (auto it = m_children.begin(); it != m_children.end(); ++it) {
                        if (it->get() == child) {
                            auto node = std::move(*it);
                            node->m_parent = nullptr;
                            m_children.erase(it);
                            return node;
                        }
                    }
                    return nullptr;
                }

                Node* GetParent() const { return m_parent; }
                const std::vector<std::unique_ptr<Node>>& GetChildren() const { return m_children; }

                template<typename T>
                T* GetComponentInChildren() const {
                    for (const auto& child : m_children) {
                        if (auto comp = dynamic_cast<T*>(child.get())) {
                            return comp;
                        }
                        if (auto comp = child->GetComponentInChildren<T>()) {
                            return comp;
                        }
                    }
                    return nullptr;
                }

                template<typename T>
                std::vector<T*> GetComponentsInChildren() const {
                    std::vector<T*> result;
                    for (const auto& child : m_children) {
                        if (auto typedNode = dynamic_cast<T*>(child.get())) {
                            result.push_back(typedNode);
                        }
                        auto childComps = child->GetComponentsInChildren<T>();
                        result.insert(result.end(), childComps.begin(), childComps.end());
                    }
                    return result;
                }

                // 渲染组件管理
                void AddRenderComponent(std::function<void(Renderer*, const Node&)> renderFunc) {
                    m_renderComponents.push_back(renderFunc);
                }

                void AddUIComponent(std::function<void(Renderer*, const Node&)> uiFunc) {
                    m_uiComponents.push_back(uiFunc);
                }

                virtual void Render(Renderer* renderer) const {
                    if (!m_visible || !m_active) return;

                    // 保存当前变换状态
                    renderer->PushTransform();

                    // 获取世界坐标
                    auto worldPos = GetWorldPosition();

                    // 计算锚点偏移
                    float pivotOffsetX = m_size.width * m_pivot.x;
                    float pivotOffsetY = m_size.height * m_pivot.y;

                    // 应用变换矩阵
                    // 1. 平移到世界坐标
                    renderer->Translate(worldPos.x, worldPos.y);

                    // 2. 应用旋转（围绕锚点）
                    renderer->Rotate(m_rotation);

                    // 3. 应用缩放
                    renderer->Scale(m_scale.x, m_scale.y);

                    // 4. 平移回原点以补偿锚点偏移，确保旋转围绕正确点
                    renderer->Translate(-pivotOffsetX, -pivotOffsetY);

                    // 执行渲染组件
                    for (const auto& renderFunc : m_renderComponents) {
                        renderFunc(renderer, *this);
                    }

                    // 渲染子节点
                    for (const auto& child : m_children) {
                        child->Render(renderer);
                    }

                    // 恢复变换状态
                    renderer->PopTransform();

                    // 渲染UI组件（不受变换影响）
                    for (const auto& uiFunc : m_uiComponents) {
                        uiFunc(renderer, *this);
                    }
                }

                D2D1_SIZE_F GetScaledSize() const {
                    return { m_size.width * m_scale.x, m_size.height * m_scale.y };
                }

                // 获取变换后的边界
                D2D1_RECT_F GetTransformedBounds() const {
                    return m_bounds;
                }

                // 回调函数设置
                void SetUpdateFunction(std::function<void(Node*, double)> updateFunc) {
                    m_updateFunction = updateFunc;
                }

                void SetCollisionCallback(std::function<void(Node*, const CollisionInfo&)> collisionFunc) {
                    m_collisionCallback = collisionFunc;
                }

                virtual void Update(double deltaTime) {
                    if (!m_active) return;

                    if (m_updateFunction) {
                        m_updateFunction(this, deltaTime);
                    }

                    for (auto& child : m_children) {
                        child->Update(deltaTime);
                    }
                }

                void OnCollision(const CollisionInfo& info) {
                    if (m_collisionCallback) {
                        m_collisionCallback(this, info);
                    }
                }

                // 自定义数据管理
                template<typename T>
                void SetCustomData(const std::wstring& key, const T& value) {
                    m_customData[key] = value;
                }

                template<typename T>
                T GetCustomData(const std::wstring& key, const T& defaultValue = T()) const {
                    auto it = m_customData.find(key);
                    if (it != m_customData.end()) {
                        const T* value = it->second.cast<T>();  // 使用 const T*
                        if (value) {
                            return *value;
                        }
                    }
                    return defaultValue;
                }

                bool HasCustomData(const std::wstring& key) const {
                    return m_customData.find(key) != m_customData.end();
                }

            protected:
                // 更新边界
                virtual void UpdateBounds() {
                    float pivotOffsetX = m_size.width * m_pivot.x;
                    float pivotOffsetY = m_size.height * m_pivot.y;

                    m_bounds = {
                        m_position.x - pivotOffsetX,
                        m_position.y - pivotOffsetY,
                        m_position.x - pivotOffsetX + m_size.width,
                        m_position.y - pivotOffsetY + m_size.height
                    };
                }

                // 碰撞检测辅助方法
                bool CheckAABBCollision(const D2D1_RECT_F& a, const D2D1_RECT_F& b) const {
                    return !(a.right < b.left || a.left > b.right ||
                        a.bottom < b.top || a.top > b.bottom);
                }

                bool CheckRectangleCollision(const Node& other) const {
                    return CheckAABBCollision(m_bounds, other.m_bounds);
                }

                bool CheckCircleCollision(const Node& other) const {
                    auto center1 = D2D1::Point2F(
                        m_bounds.left + m_size.width / 2,
                        m_bounds.top + m_size.height / 2
                    );
                    auto center2 = D2D1::Point2F(
                        other.m_bounds.left + other.m_size.width / 2,
                        other.m_bounds.top + other.m_size.height / 2
                    );

                    float radius1 = std::fmin(m_size.width, m_size.height) / 2;
                    float radius2 = std::fmin(other.m_size.width, other.m_size.height) / 2;

                    float dx = center1.x - center2.x;
                    float dy = center1.y - center2.y;
                    float distance = std::sqrt(dx * dx + dy * dy);

                    return distance < (radius1 + radius2);
                }

                bool CheckPolygonCollision(const Node& other) const {
                    // 简化的多边形碰撞检测
                    // 实际实现应该使用分离轴定理
                    return CheckAABBCollision(m_bounds, other.m_bounds);
                }

                void CalculateCollisionDetails(const Node& other, CollisionInfo& info) const {
                    // 计算碰撞方向和穿透深度
                    auto& a = m_bounds;
                    auto& b = other.m_bounds;

                    float overlapLeft = a.right - b.left;
                    float overlapRight = b.right - a.left;
                    float overlapTop = a.bottom - b.top;
                    float overlapBottom = b.bottom - a.top;

                    // 确定最小重叠方向
                    bool fromLeft = overlapLeft < overlapRight;
                    bool fromTop = overlapTop < overlapBottom;

                    float minOverlapX = fromLeft ? overlapLeft : overlapRight;
                    float minOverlapY = fromTop ? overlapTop : overlapBottom;

                    if (minOverlapX < minOverlapY) {
                        info.penetration = minOverlapX;
                        info.normal = fromLeft ? D2D1::Point2F(-1, 0) : D2D1::Point2F(1, 0);
                    }
                    else {
                        info.penetration = minOverlapY;
                        info.normal = fromTop ? D2D1::Point2F(0, -1) : D2D1::Point2F(0, 1);
                    }

                    // 计算相交区域
                    info.intersection = {
                        std::fmax(a.left, b.left),
                        std::fmax(a.top, b.top),
                        std::fmin(a.right, b.right),
                        std::fmin(a.bottom, b.bottom)
                    };
                }

                // 更新变换后的边界
                virtual void UpdateTransformedBounds() {
                    // 计算缩放后尺寸
                    float scaledWidth = m_size.width * m_scale.x;
                    float scaledHeight = m_size.height * m_scale.y;

                    // 计算缩放后的锚点偏移
                    float pivotOffsetX = scaledWidth * m_pivot.x;
                    float pivotOffsetY = scaledHeight * m_pivot.y;

                    // 根据旋转状态更新边界
                    if (m_rotation == 0.0f) {
                        // 无旋转时的简单边界计算
                        m_bounds = {
                            m_position.x - pivotOffsetX,
                            m_position.y - pivotOffsetY,
                            m_position.x - pivotOffsetX + scaledWidth,
                            m_position.y - pivotOffsetY + scaledHeight
                        };
                    }
                    else {
                        // 有旋转时的复杂边界计算
                        CalculateRotatedBounds(scaledWidth, scaledHeight, pivotOffsetX, pivotOffsetY);
                    }
                }

                // 计算旋转后的边界
                void CalculateRotatedBounds(float width, float height, float pivotOffsetX, float pivotOffsetY) {
                    // 计算四个角点相对于锚点的位置
                    float halfWidth = width / 2.0f;
                    float halfHeight = height / 2.0f;

                    std::vector<D2D1_POINT_2F> corners = {
                        { -halfWidth, -halfHeight },  // 左上
                        { halfWidth, -halfHeight },   // 右上
                        { halfWidth, halfHeight },    // 右下
                        { -halfWidth, halfHeight }    // 左下
                    };

                    // 计算旋转矩阵
                    float radians = m_rotation * (3.14159265358979323846f / 180.0f);
                    float cosAngle = std::cos(radians);
                    float sinAngle = std::sin(radians);

                    float minX = FLT_MAX, minY = FLT_MAX;
                    float maxX = -FLT_MAX, maxY = -FLT_MAX;

                    for (auto& corner : corners) {
                        // 应用旋转
                        float rotatedX = corner.x * cosAngle - corner.y * sinAngle;
                        float rotatedY = corner.x * sinAngle + corner.y * cosAngle;

                        // 转换到世界坐标并补偿锚点偏移
                        float worldX = m_position.x + rotatedX;
                        float worldY = m_position.y + rotatedY;

                        minX = std::fmin(minX, worldX);
                        minY = std::fmin(minY, worldY);
                        maxX = std::fmax(maxX, worldX);
                        maxY = std::fmax(maxY, worldY);
                    }

                    m_bounds = { minX, minY, maxX, maxY };
                }

                // 更新子节点变换
                void UpdateChildrenTransforms() {
                    for (auto& child : m_children) {
                        child->UpdateTransformedBounds();
                        child->UpdateChildrenTransforms();
                    }
                }
            };

            // 场景管理类
            class Scene {
            private:
                std::vector<std::unique_ptr<Node>> m_rootNodes;
                std::vector<Node*> m_allNodes;
                std::unordered_map<std::wstring, std::vector<Node*>> m_taggedNodes;
                mutable std::mutex m_nodesMutex; // 添加互斥锁

            public:
                Scene() = default;

                void AddNode(std::unique_ptr<Node> node) {
                    if (node) {
                        m_rootNodes.push_back(std::move(node));
                        UpdateNodeList();
                    }
                }

                std::unique_ptr<Node> RemoveNode(Node* node) {
                    if (!node) return nullptr;

                    std::lock_guard<std::mutex> lock(m_nodesMutex); // 添加线程安全

                    // 首先检查节点是否在场景中
                    auto allIt = std::find(m_allNodes.begin(), m_allNodes.end(), node);
                    if (allIt == m_allNodes.end()) {
                        return nullptr; // 节点不在场景中
                    }

                    // 从所有节点列表中移除
                    m_allNodes.erase(allIt);

                    // 从标签节点中移除（添加安全检查）
                    const std::wstring& tag = node->GetTag();
                    if (!tag.empty()) { // 确保标签不为空
                        auto tagIt = m_taggedNodes.find(tag);
                        if (tagIt != m_taggedNodes.end()) {
                            auto& taggedList = tagIt->second;
                            auto taggedIt = std::find(taggedList.begin(), taggedList.end(), node);
                            if (taggedIt != taggedList.end()) {
                                taggedList.erase(taggedIt);
                            }
                            if (taggedList.empty()) {
                                m_taggedNodes.erase(tagIt);
                            }
                        }
                    }

                    // 从根节点中移除
                    for (auto it = m_rootNodes.begin(); it != m_rootNodes.end(); ++it) {
                        if (it->get() == node) {
                            auto removed = std::move(*it);
                            m_rootNodes.erase(it);
                            return removed;
                        }

                        // 递归检查子节点
                        auto removed = RemoveChildRecursive(it->get(), node);
                        if (removed) {
                            return removed;
                        }
                    }

                    return nullptr;
                }

                void Clear() {
                    m_rootNodes.clear();
                    m_allNodes.clear();
                    m_taggedNodes.clear();
                    
                }


                void Update(double deltaTime) {
                    std::vector<Node*> nodesCopy;
                    {
                        std::lock_guard<std::mutex> lock(m_nodesMutex);
                        nodesCopy = m_allNodes; // 创建节点列表的副本
                    }

                    for (auto* node : nodesCopy) {
                        // 检查节点是否仍然有效且在场景中
                        bool nodeStillValid = false;
                        {
                            std::lock_guard<std::mutex> lock(m_nodesMutex);
                            nodeStillValid = (std::find(m_allNodes.begin(), m_allNodes.end(), node) != m_allNodes.end());
                        }

                        if (nodeStillValid && node && node->IsActive()) {
                            node->Update(deltaTime);
                        }
                    }

                    // 碰撞检测也使用副本
                    CheckCollisions(nodesCopy);
                }

                void CheckCollisions(const std::vector<Node*>& nodes) {
                    for (size_t i = 0; i < nodes.size(); ++i) {
                        if (!nodes[i] || !nodes[i]->IsActive()) continue;

                        // 只检查当前节点与后续节点的碰撞，避免重复检测
                        std::vector<Node*> otherNodes(nodes.begin() + i + 1, nodes.end());
                        auto collisions = nodes[i]->GetCollisions(otherNodes);

                        for (const auto& collision : collisions) {
                            if (collision.otherNode && nodes[i]) {
                                nodes[i]->OnCollision(collision);
                            }
                        }
                    }
                }


                void Render(Renderer* renderer) const {
                    for (const auto& node : m_rootNodes) {
                        node->Render(renderer);
                    }
                }

                // 节点查找
                Node* FindNodeByName(const std::wstring& name) const {
                    for (auto* node : m_allNodes) {
                        if (node->GetName() == name) {
                            return node;
                        }
                    }
                    return nullptr;
                }

                std::vector<Node*> FindNodesWithTag(const std::wstring& tag) const {
                    auto it = m_taggedNodes.find(tag);
                    if (it != m_taggedNodes.end()) {
                        return it->second;
                    }
                    return {};
                }

                template<typename T>
                T* FindNodeOfType() const {
                    for (auto* node : m_allNodes) {
                        if (auto typedNode = dynamic_cast<T*>(node)) {
                            return typedNode;
                        }
                    }
                    return nullptr;
                }

                template<typename T>
                std::vector<T*> FindNodesOfType() const {
                    std::vector<T*> result;
                    for (auto* node : m_allNodes) {
                        if (auto typedNode = dynamic_cast<T*>(node)) {
                            result.push_back(typedNode);
                        }
                    }
                    return result;
                }

                const std::vector<Node*>& GetAllNodes() const { return m_allNodes; }

            private:


                void UpdateNodeList() {
                    m_allNodes.clear();
                    m_taggedNodes.clear();

                    for (const auto& rootNode : m_rootNodes) {
                        CollectNodes(rootNode.get());
                    }
                }

                void CollectNodes(Node* node) {
                    if (!node) return;

                    m_allNodes.push_back(node);
                    m_taggedNodes[node->GetTag()].push_back(node);

                    for (const auto& child : node->GetChildren()) {
                        CollectNodes(child.get());
                    }
                }

                void CheckCollisions() {
                    for (size_t i = 0; i < m_allNodes.size(); ++i) {
                        if (!m_allNodes[i]->IsActive()) continue;

                        auto collisions = m_allNodes[i]->GetCollisions(m_allNodes);
                        for (const auto& collision : collisions) {
                            m_allNodes[i]->OnCollision(collision);
                        }
                    }
                }

                std::unique_ptr<Node> RemoveChildRecursive(Node* parent, Node* target){
                    if (!parent) return nullptr;

                    auto& children = const_cast<std::vector<std::unique_ptr<Node>>&>(parent->GetChildren());
                    for (auto it = children.begin(); it != children.end(); ++it) {
                        if (it->get() == target) {
                            auto removed = std::move(*it);
                            children.erase(it);
                            return removed;
                        }

                        // 递归检查
                        auto removed = RemoveChildRecursive(it->get(), target);
                        if (removed) {
                            return removed;
                        }
                    }
                    return nullptr;
                }
            };

            // 具体节点类型

            // 精灵节点 - 显示纹理或颜色
            class SpriteNode : public Node {
            private:
                std::wstring m_textureKey;
                D2D1_COLOR_F m_tint;
                float m_opacity;

            public:
                SpriteNode(const std::wstring& name = L"Sprite")
                    : Node(name), m_tint(Colors::White()), m_opacity(1.0f) {

                    // 默认渲染组件
                    AddRenderComponent([this](Renderer* renderer, const Node& node) {
                        if (!m_textureKey.empty()) {
                            auto* bitmap = renderer->GetCachedBitmap(m_textureKey);
                            if (bitmap) {
                                renderer->DrawBitmap(bitmap, 0, 0, GetSize().width, GetSize().height, m_opacity);
                            }
                        }
                        else {
                            // 后备渲染：彩色矩形
                            renderer->FillRect(0, 0, GetSize().width, GetSize().height, m_tint);
                            renderer->DrawRect(0, 0, GetSize().width, GetSize().height, Colors::Black());
                        }
                        });
                }

                void SetTexture(const std::wstring& textureKey) {
                    m_textureKey = textureKey;
                }

                void SetTint(const D2D1_COLOR_F& tint) {
                    m_tint = tint;
                }

                void SetOpacity(float opacity) {
                    m_opacity = opacity;
                }
            };

            // 文本节点
            class TextNode : public Node {
            private:
                std::wstring m_text;
                std::wstring m_fontFamily;
                float m_fontSize;
                D2D1_COLOR_F m_color;
                DWRITE_TEXT_ALIGNMENT m_alignment;

            public:
                TextNode(const std::wstring& name = L"Text")
                    : Node(name), m_text(L"Text"), m_fontFamily(L"Arial"), m_fontSize(16.0f),
                    m_color(Colors::Black()), m_alignment(DWRITE_TEXT_ALIGNMENT_LEADING) {

                    SetSize(200, 50);

                    AddRenderComponent([this](Renderer* renderer, const Node& node) {
                        auto size = GetSize();
                        renderer->DrawText(m_text, 0, 0, size.width, size.height, m_color,
                            m_fontFamily, m_fontSize, DWRITE_FONT_WEIGHT_NORMAL,
                            DWRITE_FONT_STYLE_NORMAL, m_alignment);
                        });
                }

                void SetText(const std::wstring& text) {
                    m_text = text;
                }

                void SetFont(const std::wstring& fontFamily, float size) {
                    m_fontFamily = fontFamily;
                    m_fontSize = size;
                }

                void SetColor(const D2D1_COLOR_F& color) {
                    m_color = color;
                }

                void SetAlignment(DWRITE_TEXT_ALIGNMENT alignment) {
                    m_alignment = alignment;
                }
            };

            // 动画精灵节点
            class AnimatedSpriteNode : public SpriteNode {
            private:
                std::vector<std::wstring> m_animationFrames;
                float m_frameDuration;
                float m_currentTime;
                int m_currentFrame;
                bool m_looping;
                bool m_playing;

            public:
                AnimatedSpriteNode(const std::wstring& name = L"AnimatedSprite")
                    : SpriteNode(name), m_frameDuration(0.1f), m_currentTime(0),
                    m_currentFrame(0), m_looping(true), m_playing(false) {

                    SetUpdateFunction([this](Node* node, double deltaTime) {
                        if (m_playing && m_animationFrames.size() > 1) {
                            m_currentTime += static_cast<float>(deltaTime);

                            if (m_currentTime >= m_frameDuration) {
                                m_currentTime = 0;
                                m_currentFrame++;

                                if (m_currentFrame >= m_animationFrames.size()) {
                                    if (m_looping) {
                                        m_currentFrame = 0;
                                    }
                                    else {
                                        m_currentFrame = static_cast<int>(m_animationFrames.size()) - 1;
                                        m_playing = false;
                                    }
                                }

                                if (m_currentFrame < m_animationFrames.size()) {
                                    SetTexture(m_animationFrames[m_currentFrame]);
                                }
                            }
                        }
                        });
                }

                void SetAnimationFrames(const std::vector<std::wstring>& frames) {
                    m_animationFrames = frames;
                    if (!frames.empty()) {
                        SetTexture(frames[0]);
                    }
                }

                void SetFrameDuration(float duration) {
                    m_frameDuration = duration;
                }

                void Play() {
                    m_playing = true;
                    m_currentFrame = 0;
                    m_currentTime = 0;
                    if (!m_animationFrames.empty()) {
                        SetTexture(m_animationFrames[0]);
                    }
                }

                void Stop() {
                    m_playing = false;
                }

                void SetLooping(bool looping) {
                    m_looping = looping;
                }

                bool IsPlaying() const {
                    return m_playing;
                }
            };

            // 按钮节点
            class ButtonNode : public Node {
            private:
                std::wstring m_text;
                D2D1_COLOR_F m_normalColor;
                D2D1_COLOR_F m_hoverColor;
                D2D1_COLOR_F m_pressedColor;
                bool m_isHovered;
                bool m_isPressed;
                std::function<void()> m_onClick;

            public:
                ButtonNode(const std::wstring& name = L"Button")
                    : Node(name), m_text(L"Button"),
                    m_normalColor(Colors::LightGray()),
                    m_hoverColor(Colors::Gray()),
                    m_pressedColor(Colors::DarkGray()),
                    m_isHovered(false), m_isPressed(false) {

                    SetSize(120, 40);
                    SetTag(L"UI");

                    AddRenderComponent([this](Renderer* renderer, const Node& node) {
                        auto size = GetSize();
                        D2D1_COLOR_F color = m_normalColor;

                        if (m_isPressed) {
                            color = m_pressedColor;
                        }
                        else if (m_isHovered) {
                            color = m_hoverColor;
                        }

                        renderer->FillRoundedRect(0, 0, size.width, size.height, 5, color);
                        renderer->DrawRoundedRect(0, 0, size.width, size.height, 5, Colors::DarkGray(), 2);

                        renderer->DrawText(m_text, 0, 0, size.width, size.height, Colors::Black(),
                            L"Arial", 14, DWRITE_FONT_WEIGHT_NORMAL,
                            DWRITE_FONT_STYLE_NORMAL, DWRITE_TEXT_ALIGNMENT_CENTER);
                        });
                }

                void SetText(const std::wstring& text) {
                    m_text = text;
                }

                void SetColors(const D2D1_COLOR_F& normal, const D2D1_COLOR_F& hover, const D2D1_COLOR_F& pressed) {
                    m_normalColor = normal;
                    m_hoverColor = hover;
                    m_pressedColor = pressed;
                }

                void SetOnClick(std::function<void()> onClick) {
                    m_onClick = onClick;
                }

                // 处理鼠标输入（需要在外部调用）
                void ProcessMouseInput(int mouseX, int mouseY, bool mousePressed) {
                    auto worldPos = GetWorldPosition();
                    auto size = GetSize();

                    D2D1_RECT_F buttonRect = {
                        worldPos.x, worldPos.y,
                        worldPos.x + size.width,
                        worldPos.y + size.height
                    };

                    bool wasHovered = m_isHovered;
                    m_isHovered = (mouseX >= buttonRect.left && mouseX <= buttonRect.right &&
                        mouseY >= buttonRect.top && mouseY <= buttonRect.bottom);

                    if (m_isHovered && mousePressed) {
                        m_isPressed = true;
                    }
                    else if (!mousePressed) {
                        if (m_isPressed && m_isHovered && m_onClick) {
                            m_onClick();
                        }
                        m_isPressed = false;
                    }
                }
            };

            // 辅助函数
            inline void SetCenterPivot(Node* node) {
                if (node) {
                    node->SetPivot(0.5f, 0.5f);
                }
            }

            template<typename T>
            std::unique_ptr<T> CreateCenteredNode(const std::wstring& name, float width, float height) {
                auto node = std::make_unique<T>(name);
                node->SetSize(width, height);
                node->SetPivot(0.5f, 0.5f);  // 设置中心锚点
                return node;
            }

        } // namespace NodeSystem

    }
}