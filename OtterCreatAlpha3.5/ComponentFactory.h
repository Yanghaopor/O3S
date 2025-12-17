#pragma once

#include "IComponent.h"
#include "OtterJSON.h"
#include <vector>
#include <string>
#include <memory>
#include <functional>
#include <map>

namespace Otter {

    // 定义一个函数指针类型，用于创建IComponent的实例
    using ComponentCreator = std::function<std::unique_ptr<IComponent>()>;

    /**
     * @brief 组件工厂，负责根据JSON配置创建和管理UI组件。
     */
    class ComponentFactory {
    public:
        /**
         * @brief 注册一个新的组件类型。
         * @param typeName 组件的类型名称 (例如 "Button")。
         * @param creator 一个能创建该组件实例的函数。
         */
        void RegisterComponent(const std::string& typeName, ComponentCreator creator) {
            m_creators[typeName] = creator;
        }

        /**
         * @brief 根据JSON配置文件加载并创建所有组件。
         * @param jsonFilePath JSON文件的路径。
         * @param pWindow 指向父窗口的指针。
         * @return 如果加载和创建成功，返回true。
         */
        bool LoadComponents(const std::string& jsonFilePath, OtterWindow* pWindow) {
            Otter::JSON jsonParser;
            if (!jsonParser.LoadFromFile(jsonFilePath)) {
                // 可以在这里添加错误日志
                return false;
            }

            auto componentsConfig = jsonParser.GetJson()["components"];
            for (const auto& config : componentsConfig) {
                std::string type = config.value("type", "");
                auto it = m_creators.find(type);
                if (it != m_creators.end()) {
                    // 找到了对应的创建函数，开始创建组件
                    std::unique_ptr<IComponent> component = it->second(); // 调用创建函数
                    if (component->Initialize(config, pWindow)) {
                        m_components.push_back(std::move(component));
                    }
                } else {
                    // 未注册的组件类型，可以添加警告日志
                }
            }
            return true;
        }

        /**
         * @brief 绘制所有已创建的组件。
         */
        void DrawAll() {
            for (auto& component : m_components) {
                component->Draw();
            }
        }

        /**
         * @brief 获取所有组件的列表。
         */
        const std::vector<std::unique_ptr<IComponent>>& GetComponents() const {
            return m_components;
        }

    private:
        // 存储从类型名称到创建函数的映射
        std::map<std::string, ComponentCreator> m_creators;
        // 存储所有已创建的组件实例
        std::vector<std::unique_ptr<IComponent>> m_components;
    };
}
