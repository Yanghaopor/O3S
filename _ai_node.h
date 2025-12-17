#pragma once
#include "_call_for_AI_flow.h"
#include <vector>
#include "tool.h"
#include "Prompt_Constant.h"

namespace AIcline {
    class _ai_flow_node {
    private:
        int _Temperature, _MaxTokens, _TopP;
        std::string _prompt, _sendMessage, _model, _key, _ApiBase, _receive;
        bool _Object_Memory = true;
        std::vector<std::string> ObjectMemory;
        std::unique_ptr<ai_client::request_config> config = std::make_unique<ai_client::request_config>();
        ai_client::ai_api_client ai_client;

        // 转换辅助函数
        std::string convert_wstring_to_utf8(const std::wstring& wstr) {
            return ai_client::encoding_utils::utf16_to_utf8(wstr);
        }

    public:
        void set_Object_Memory(bool enable) {
            _Object_Memory = enable;
        }

        _ai_flow_node(std::string ApiBase, std::string key, std::string model,
            int TopP, int MaxTokens, int Temperature) :
            _ApiBase(ApiBase), _key(key), _model(model), _TopP(TopP),
            _MaxTokens(MaxTokens), _Temperature(Temperature) {
            config->api_key = _key;
            config->api_url = _ApiBase;
            config->model = _model;
            config->top_p = _TopP;
            config->max_tokens = _MaxTokens;
            config->temperature = _Temperature;
            config->max_retries = 3;
            config->stream = false;
            config->timeout_seconds = 300;

            config->validate();
            ai_client = ai_client::ai_api_client(*config);
            ObjectMemory.clear();
        }

        _ai_flow_node() = default;
        ~_ai_flow_node() { ObjectMemory.clear(); }

        void set_max_tokens(int max_tokens) {
            ai_client.set_max_tokens(max_tokens);
        }

        std::string send_message_and_receives(const std::string& msg) {
            if (_prompt.empty()) return "Error: Empty prompt";

            ai_client.clear_context();
            ai_client.add_message(ai_client::message_role::system, _prompt);
            ai_client.add_message(ai_client::message_role::user, msg);

            auto Data = ai_client.send_chat_request();

            if (Data.is_success()) {
                if (_Object_Memory) {
                    ObjectMemory.push_back(msg);
                    if (Data.content.size() > 400) {
                        std::cout << "响应数据超过400字符，进行摘要处理\n";
                        // 转换wstring常量到UTF-8
                        std::string summary_data = send_message_and_receive_no_memory(
                            convert_wstring_to_utf8(Triplet_Extraction_Prompt),
                            Data.content
                        );
                        ObjectMemory.push_back((summary_data.find("Error:") == std::string::npos)
                            ? summary_data : Data.content);
                    }
                    else {
                        ObjectMemory.push_back(Data.content);
                    }
                    Self_Summarize_Memory();
                }
                return Data.content;
            }
            return "Error: " + Data.error_message;
        }

        std::string send_message_and_receive(const std::string& msg) {
            if (_prompt.empty()) return "Error: Empty prompt";
            //std::cout << "使用提示词：" << msg << std::endl;
            
            // 只有在上下文为空时添加系统提示词，避免重复
            if (ai_client.get_config().messages.empty()) {
                ai_client.add_message(ai_client::message_role::system, _prompt);
            }
            
            ai_client.add_message(ai_client::message_role::user, msg);

            auto Data = ai_client.send_chat_request();
            
            if (Data.is_success()) {
                // 将助手的回复添加到上下文，保持对话连贯性
                ai_client.add_message(ai_client::message_role::assistant, Data.content);
                return Data.content;
            }
            return "Error: " + Data.error_message;
        }

        bool set_prompt(const std::string& prompt) {
            try {
                _prompt = prompt;
                return true;
            }
            catch (const std::exception& e) {
                std::cout << "设置提示词失败：" << e.what() << std::endl;
                return false;
            }
        }

        //清空记忆
        void clear_ObjectMemory() {
            ObjectMemory.clear();
		}

		//清空上下文
        void clear_context() {
            ai_client.clear_context();
		}

    private:
        std::string send_message_and_receive_no_memory(const std::string& prompt, const std::string& msg) {
            ai_client.clear_context();
            ai_client.add_message(ai_client::message_role::system, prompt);
            ai_client.add_message(ai_client::message_role::user, msg);

            auto Data = ai_client.send_chat_request();
            return Data.is_success() ? Data.content : "Error: " + Data.error_message;
        }

        void Self_Summarize_Memory() {
            if (ObjectMemory.size() < 60) return;

            std::string combined_memory;
            for (const auto& memory : ObjectMemory) {
                combined_memory += memory + "\n";
            }

            // 转换wstring常量到UTF-8
            std::string summary_data = send_message_and_receive_no_memory(
                convert_wstring_to_utf8(Triplet_Extraction_Prompt),
                combined_memory
            );

            if (summary_data.find("Error:") == std::string::npos) {
                ObjectMemory.clear();
                ObjectMemory.push_back(summary_data);
            }
            else {
                std::cout << "记忆合并失败\n";
            }
        }
    };
}