#pragma once

#include "OtterJSON.h"
#include <string>
#include <memory>

namespace Otter {

    // 前向声明，避免头文件循环引用
    class OtterWindow; 

    /**
     * @brief 组件接口基类 (Abstract Base Class)
     * 所有UI组件（如按钮、标签、面板等）都必须从此类继承。
     * 它定义了所有组件共有的基本行为和属性。
     */
    class IComponent {
    public:
        // 虚析构函数，确保派生类的析构函数能被正确调用
        virtual ~IComponent() = default;

        /**
         * @brief 从JSON配置中加载并初始化组件。
         * @param jsonConfig 包含该组件所有配置信息的JSON对象。
         * @param pWindow 指向父窗口的指针，用于组件绘制和交互。
         * @return 如果初始化成功，返回true；否则返回false。
         */
        virtual bool Initialize(const nlohmann::json& jsonConfig, OtterWindow* pWindow) = 0;

        /**
         * @brief 绘制组件。
         * 每个组件将根据自己的类型和属性来实现具体的绘制逻辑。
         */
        virtual void Draw() = 0;

        /**
         * @brief 处理事件。
         * @param eventName 事件名称 (例如 "onClick")。
         * @param eventArgs 事件参数。
         */
        virtual void HandleEvent(const std::string& eventName, const nlohmann::json& eventArgs) = 0;

        const std::string& GetId() const { return m_id; }
        const std::string& GetType() const { return m_type; }

    protected:
        std::string m_id;   // 组件的唯一ID
        std::string m_type; // 组件的类型 (e.g., "Button", "Label")
        int m_x, m_y, m_width, m_height; // 组件的位置和尺寸

        OtterWindow* m_pWindow = nullptr; // 指向所属窗口
    };
}
