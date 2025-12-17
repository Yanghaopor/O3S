#pragma once
#include "_ai_node.h"
#include <nlohmann/json.hpp>
#include "FileEdit.h"
#include <string>
#include <iostream>
#include <vector>
#include <regex>

/**
 * @brief AI智能体构建器类，用于创建和管理AI智能体，支持文件操作和命令执行
 */
class AgentBuilder {
private:
    int _Temperature;                     ///< 温度参数，控制生成文本的随机性
    int _MaxTokens;                       ///< 最大token数，控制生成文本长度
    int _TopP;                            ///< Top-P采样参数
    std::string _prompt;                  ///< 当前提示词
    std::string _sendMessage;             ///< 发送给AI的消息
    std::string _model;                   ///< AI模型名称
    std::string _key;                     ///< API密钥
    std::string _ApiBase;                 ///< API基础URL
    std::string _receive;                 ///< 接收到的响应
    std::string _workplace;               ///< 工作目录路径
    AIcline::_ai_flow_node NdoeAgent;     ///< AI流程节点，用于与AI模型通信
    EditIO::FileHandler fileHandler;      ///< 文件处理器，提供文件操作功能
    EditIO::CmdExecutor cmdExecutor;      ///< 命令执行器，提供命令执行和通道管理功能
    bool NoSuccess = true;                ///< 任务是否未完成标志，true表示任务未完成
    std::string _finalOutput;             ///< 任务完成后的最终输出
    std::function<void(std::string type, std::string content)> progress_callback; ///< 进度回调函数

    /**
     * @brief 将宽字符串转换为UTF-8编码
     * @param wstr 要转换的宽字符串
     * @return UTF-8编码的字符串
     */
    std::string convert_wstring_to_utf8(const std::wstring& wstr) {
        return ai_client::encoding_utils::utf16_to_utf8(wstr);
    }

public:
    /**
     * @brief AgentBuilder构造函数
     * @param ApiBase API基础URL
     * @param key API密钥
     * @param model AI模型名称
     * @param TopP Top-P采样参数
     * @param MaxTokens 最大token数
     * @param Temperature 温度参数
     * @param workplace 工作目录路径
     */
    AgentBuilder(std::string ApiBase, std::string key, std::string model,
        int TopP, int MaxTokens, int Temperature, std::string workplace) :
        _ApiBase(ApiBase), _key(key), _model(model), _TopP(TopP),
        _MaxTokens(MaxTokens), _Temperature(Temperature), _workplace(workplace),
        NdoeAgent(_ApiBase, _key, _model, _TopP, _MaxTokens, _Temperature),
        fileHandler(workplace), cmdExecutor(workplace) {
    }

    /**
     * @brief 设置最大token数
     * @param max_tokens 新的最大token数
     */
    void set_max_tokens(int max_tokens) {
        _MaxTokens = max_tokens;
        NdoeAgent.set_max_tokens(max_tokens);
    }

    /**
     * @brief 设置进度回调函数
     * @param callback 回调函数
     */
    void set_progress_callback(std::function<void(std::string type, std::string content)> callback) {
        progress_callback = callback;
    }

    /**
     * @brief 获取任务完成后的最终输出
     * @return 任务完成后的UTF-8字符串输出
     */
    std::string get_final_output() const {
        return _finalOutput;
    }

    /**
     * @brief 设置任务并执行
     * @param prompt 任务提示词
     * @return true 任务处理完成，false 任务处理失败或中断
     *
     * @note 该方法会将提示词发送给AI模型，解析AI返回的工具调用请求，
     *       执行相应的工具，并将结果反馈给AI，循环直到任务完成或达到最大迭代次数
     */
    bool _setTask(std::string prompt) {
        if (progress_callback) progress_callback("log", "Task started with prompt: " + prompt);

        // 确保任务开始时上下文和记忆是空的，防止上次任务的残留导致截断或干扰
        NdoeAgent.clear_context();
        NdoeAgent.clear_ObjectMemory();

        // 转换wstring常量到UTF-8并设置AI提示词
        NdoeAgent.set_prompt(convert_wstring_to_utf8(_AgentEdot));

        // 发送初始提示词给AI并接收响应
        std::string _primitive_data = NdoeAgent.send_message_and_receive(prompt);
        // std::cout << _primitive_data << std::endl; // Silenced for Main Agent privacy
        if (progress_callback) progress_callback("log", "AI Response: " + _primitive_data);

        int _iter = 0;                    ///< 迭代计数器
        int _repeat = 0;                  ///< 重复计数器，用于检测循环
        std::string _last_tool;           ///< 上次执行的工具结果
        std::string _effective_tool_result; ///< 上次有效的工具执行结果(用于防止AI忘记包含结果)
        std::string _last_primitive = _primitive_data; ///< 上次的原始数据
        _finalOutput.clear();             ///< 清空最终输出

        // 循环执行工具调用，直到任务完成或达到最大迭代次数
        while (NoSuccess) {
            // 分析并执行AI返回的工具调用
            std::string _tool_result = Analyze_and_run(_primitive_data);
            // std::cout << _tool_result << std::endl; // Silenced for Main Agent privacy
            if (progress_callback) progress_callback("log", "Tool Result: " + _tool_result);

            // 捕获有效的工具执行结果
            if (_tool_result.find("[CmdExecutor Result]:") != std::string::npos || 
                _tool_result.find("[FileHandler Result]:") != std::string::npos) {
                _effective_tool_result = _tool_result;
            }

            // 检测是否陷入死循环（工具结果和原始数据均未变化）
            if (_tool_result == _last_tool && _primitive_data == _last_primitive) {
                _repeat++;
            }
            else {
                _repeat = 0; // 重置重复计数器
            }

            // 更新上次记录
            _last_tool = _tool_result;
            _last_primitive = _primitive_data;

            // 如果连续重复2次，认为任务失败，退出循环
            if (_repeat >= 2) {
                NoSuccess = false;
                break;
            }

            // 将工具执行结果发送给AI，获取下一步指令
            _primitive_data = NdoeAgent.send_message_and_receive(_tool_result);
            // std::cout << _primitive_data << std::endl; // Silenced for Main Agent privacy
            if (progress_callback) progress_callback("log", "AI Response: " + _primitive_data);

            // 防止无限循环，最多迭代100次
            if (++_iter >= 100) {
                NoSuccess = false;
                break;
            }
        }

        // 从最后一次响应中提取最终输出消息
        extract_final_output(_primitive_data);

        // --- Safety Net Logic Start ---
        // If final output is generic/empty but we have a tool result, append it.
        if (!_effective_tool_result.empty()) {
             // Check for generic messages
             std::string lowerOut = _finalOutput;
             std::transform(lowerOut.begin(), lowerOut.end(), lowerOut.begin(), ::tolower);
             
             bool isGeneric = false;
             if (lowerOut.length() < 100) { // Only check short messages
                 const std::vector<std::string> generics = {
                     "completed", "success", "done", "finished", "retrieved", "acquired", 
                     "完成", "成功", "获取", "结束", "已"
                 };
                 for (const auto& g : generics) {
                     if (lowerOut.find(g) != std::string::npos) {
                         isGeneric = true;
                         break;
                     }
                 }
             }

             // If generic or empty, append the last tool result
             if (_finalOutput.empty() || isGeneric) {
                 _finalOutput += "\n\n[System Auto-Append Last Tool Result]:\n" + _effective_tool_result;
             }
        }
        // --- Safety Net Logic End ---

		NdoeAgent.clear_context(); // 清理AI上下文
        // 重置任务状态，为下次任务做准备
        NoSuccess = true;
        return true;
    }

    /**
     * @brief 从AI响应中提取最终输出消息
     * @param response_data AI响应的原始数据
     */
    void extract_final_output(const std::string& response_data) {
        try {
            // 尝试解析JSON
            std::vector<json> items;
            int depth = 0;
            size_t start = 0;
            bool in_str = false;
            bool esc = false;

            // 手动解析JSON，处理可能的多个JSON对象
            for (size_t i = 0; i < response_data.size(); ++i) {
                char c = response_data[i];
                if (in_str) {
                    if (esc) esc = false;
                    else if (c == '\\') esc = true;
                    else if (c == '"') in_str = false;
                }
                else {
                    if (c == '"') in_str = true;
                    else if (c == '{') {
                        if (depth == 0) start = i;
                        depth++;
                    }
                    else if (c == '}') {
                        if (depth > 0) depth--;
                        if (depth == 0) {
                            items.push_back(json::parse(response_data.substr(start, i - start + 1)));
                        }
                    }
                }
            }

            // 如果没有找到JSON对象，尝试直接解析整个字符串
            if (items.empty()) {
                try {
                    items.push_back(json::parse(response_data));
                }
                catch (...) {
                    // 如果不是JSON格式，将整个响应作为输出
                    _finalOutput = response_data;
                    return;
                }
            }

            // 遍历所有JSON对象，查找Msg字段
            for (auto& parsed_data : items) {
                if (parsed_data.contains("Msg") && parsed_data["Msg"].is_string()) {
                    _finalOutput = parsed_data["Msg"].get<std::string>();
                    break;
                }
                else if (parsed_data.contains("output") && parsed_data["output"].is_string()) {
                    _finalOutput = parsed_data["output"].get<std::string>();
                    break;
                }
            }

            // 如果没有找到Msg或output字段，使用最后一个JSON对象的dump或整个响应
            if (_finalOutput.empty() && !items.empty()) {
                _finalOutput = items.back().dump();
            }
            else if (_finalOutput.empty()) {
                _finalOutput = response_data;
            }
        }
        catch (const std::exception& e) {
            // JSON解析错误，将整个响应作为输出
            _finalOutput = response_data;
        }
    }

    /**
     * @brief 解析ToDo字符串为JSON数组
     * @param todo_str ToDo字符串，格式如 "1.xxx[完成],2.xxx[未完成]..."
     * @return JSON数组
     */
    json parse_todo_string(const std::string& todo_str) {
        json items = json::array();
        std::string str = todo_str;
        
        // 简单的逗号分割，实际可能需要更复杂的解析来处理内容中包含逗号的情况
        // 这里假设任务描述中不包含逗号，或者使用更智能的分割
        size_t pos = 0;
        std::string token;
        while ((pos = str.find(",")) != std::string::npos) {
            token = str.substr(0, pos);
            items.push_back(parse_todo_item(token));
            str.erase(0, pos + 1);
        }
        if (!str.empty()) {
            items.push_back(parse_todo_item(str));
        }
        return items;
    }

    /**
     * @brief 解析单个ToDo项
     * @param item_str 单个任务字符串，如 "1.xxx[完成]"
     * @return JSON对象 {"content": "...", "status": "..."}
     */
    json parse_todo_item(std::string item_str) {
        json item;
        std::string status = "pending";
        std::string content = item_str;

        // 使用正则匹配状态标签，支持 [完成], 【完成】, [Done] 等多种格式及空格
        try {
            std::regex re_completed(R"(\[\s*完成\s*\]|【\s*完成\s*】|\[\s*Done\s*\])");
            std::regex re_inprogress(R"(\[\s*进行中\s*\]|【\s*进行中\s*】|\[\s*In\s*Progress\s*\])");
            std::regex re_pending(R"(\[\s*未完成\s*\]|【\s*未完成\s*】|\[\s*Pending\s*\])");

            std::smatch match;
            if (std::regex_search(item_str, match, re_completed)) {
                status = "completed";
                content = item_str.substr(0, match.position());
            } else if (std::regex_search(item_str, match, re_inprogress)) {
                status = "in_progress";
                content = item_str.substr(0, match.position());
            } else if (std::regex_search(item_str, match, re_pending)) {
                status = "pending";
                content = item_str.substr(0, match.position());
            }
        } catch (...) {
            // 正则出错回退到简单查找
             if (item_str.find("[完成]") != std::string::npos) {
                status = "completed";
                size_t p = item_str.find("[完成]");
                content = item_str.substr(0, p);
            }
        }

        // 清理内容的前后空格
        if (!content.empty()) {
            size_t first = content.find_first_not_of(" \t\r\n");
            if (first != std::string::npos) {
                content.erase(0, first);
                size_t last = content.find_last_not_of(" \t\r\n");
                if (last != std::string::npos) {
                    content.erase(last + 1);
                }
            } else {
                content.clear(); // 全是空格
            }
        }

        item["content"] = content;
        item["status"] = status;
        return item;
    }

    /**
     * @brief 分析AI返回的数据并执行相应的工具
     * @param _primitive_data AI返回的原始数据，应为JSON格式
     * @return 工具执行结果，JSON格式字符串
     *
     * @note 该方法解析AI返回的JSON数据，识别其中的工具调用请求，
     *       并调用相应的工具执行器（FileHandler或CmdExecutor）
     */
    std::string Analyze_and_run(const std::string& _primitive_data) {
        json response;
        std::string _return_data;

        try {
            // 解析JSON数据，处理可能的多JSON对象情况
            std::vector<json> items;
            int depth = 0;
            size_t start = 0;
            bool in_str = false;  ///< 是否在字符串内部
            bool esc = false;     ///< 是否遇到转义字符

            // 手动解析JSON，处理可能的多个JSON对象
            for (size_t i = 0; i < _primitive_data.size(); ++i) {
                char c = _primitive_data[i];
                if (in_str) {
                    if (esc) esc = false; // 转义字符处理
                    else if (c == '\\') esc = true;
                    else if (c == '"') in_str = false;
                }
                else {
                    if (c == '"') in_str = true;
                    else if (c == '{') {
                        if (depth == 0) start = i; // 记录JSON对象开始位置
                        depth++;
                    }
                    else if (c == '}') {
                        if (depth > 0) depth--;
                        if (depth == 0) {
                            // 提取完整JSON对象并解析
                            items.push_back(json::parse(_primitive_data.substr(start, i - start + 1)));
                        }
                    }
                }
            }

            // 如果没有找到JSON对象，尝试直接解析整个字符串
            if (items.empty()) items.push_back(json::parse(_primitive_data));

            bool anyEnd = false; ///< 是否有任何JSON对象标记了任务结束

            // 处理每个解析出的JSON对象
            for (auto& parsed_data : items) {
                // 检查是否有待办事项
                if (parsed_data.contains("ToDo")) {
                    if (progress_callback) {
                        std::string todo_str = parsed_data["ToDo"].get<std::string>();
                        json todo_array = parse_todo_string(todo_str);
                        progress_callback("todo", todo_array.dump());
                    }
                }
                // 兼容旧格式或幻觉
                else if (parsed_data.contains("todos")) {
                    if (progress_callback) {
                         // 如果是数组直接dump，如果是字符串则解析
                        if (parsed_data["todos"].is_array()) {
                            progress_callback("todo", parsed_data["todos"].dump());
                        } else if (parsed_data["todos"].is_string()) {
                            std::string todo_str = parsed_data["todos"].get<std::string>();
                            json todo_array = parse_todo_string(todo_str);
                            progress_callback("todo", todo_array.dump());
                        }
                    }
                }

                // 检查任务是否结束
                if (parsed_data.contains("isEnd")) {
                    anyEnd = anyEnd || parsed_data["isEnd"].get<bool>();
                }

                // 检查是否有工具调用
                if (parsed_data.contains("tool")) {
                    auto& tool = parsed_data["tool"];

                    // 处理CMD执行器调用（支持单次命令和通道操作）
                    if (tool.contains("CmdExecutor")) {
                        json _cmdJson = tool["CmdExecutor"];

                        // 如果CmdExecutor不为空且包含action，才处理
                        // 移除Agent层面的额外验证，因为FileEdit.h中已经包含了完整的验证逻辑
                        // 这样可以支持get_working_directory等不需要command/channel_id的操作
                        if (!_cmdJson.empty() && _cmdJson.contains("action")) {
                            _return_data += "\n[CmdExecutor Result]:\n" + cmdExecutor.process(_cmdJson.dump());
                        }
                    }

                    // 处理文件处理器调用
                    if (tool.contains("FileHandler")) {
                        json _fileJson = tool["FileHandler"];
                        _return_data += "\n[FileHandler Result]:\n" + fileHandler.process(_fileJson.dump());
                    }
                }
            }

            // 更新任务状态：如果任何JSON对象标记结束，则任务完成
            NoSuccess = !anyEnd;

            // 如果没有工具执行，返回原始数据（确保UTF-8有效性，避免截断导致乱码）
            if (_return_data.empty()) {
                std::string raw_preview;
                if (_primitive_data.size() > 100) {
                    // 截取前100个字节，然后清理可能无效的UTF-8尾部
                    std::string sub = _primitive_data.substr(0, 100);
                    raw_preview = EditIO::ensureUTF8(sub);
                } else {
                    raw_preview = EditIO::ensureUTF8(_primitive_data);
                }
                _return_data = "No tools executed. Original data: " + raw_preview;
            }

            return _return_data;

        }
        catch (const std::exception& e) {
            // JSON解析错误处理
            response["error"] = std::string("JSON parsing error: ") + e.what();
            response["success"] = false;
            return response.dump();
        }
    }
};