#pragma once

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winhttp.h>
#include <string>
#include <vector>
#include <map>
#include <memory>
#include <functional>
#include <iostream>
#include <sstream>
#include <iomanip>
#include <cstdint>
#include <chrono>
#include <thread>
#include <fstream>
#include <optional>
#include <variant>
#include <algorithm>
#include <nlohmann/json.hpp>

#pragma comment(lib, "winhttp.lib")

namespace ai_client {

    // ============================================
    // 错误码定义
    // ============================================
    enum class error_code {
        success = 0,
        http_error,
        network_error,
        timeout,
        invalid_json,
        invalid_parameter,
        file_not_found,
        api_key_missing,
        rate_limit_exceeded,
        insufficient_quota,
        model_not_found,
        authentication_failed,
        server_error,
        unknown_error
    };

    // ============================================
    // URL解析结果 (UTF-8)
    // ============================================
    struct url_components {
        std::string host;
        std::string path;
        INTERNET_PORT port = 0;
        bool is_https = false;
    };

    // ============================================
    // 基础类型定义 (UTF-8)
    // ============================================
    using string = std::string;
    using json_object = std::map<string, string>;
    using json_array = std::vector<string>;

    // 参数值类型
    using param_value = std::variant<
        string,
        int,
        double,
        bool,
        json_object,
        json_array,
        std::nullptr_t
    >;

    // ============================================
    // 消息角色定义
    // ============================================
    enum class message_role {
        system,
        user,
        assistant,
        function,
        tool
    };

    // ============================================
    // 聊天消息结构 (UTF-8)
    // ============================================
    struct chat_message {
        message_role role;
        string content;
        string name;           // 可选：参与者名称

        chat_message(message_role r, string c, string n = "")
            : role(r)
            , content(std::move(c))
            , name(std::move(n)) {
        }

        // 转换为JSON对象
        json_object to_json() const {
            json_object obj;

            // 角色字符串
            string role_str;
            switch (role) {
            case message_role::system: role_str = "system"; break;
            case message_role::user: role_str = "user"; break;
            case message_role::assistant: role_str = "assistant"; break;
            case message_role::function: role_str = "function"; break;
            case message_role::tool: role_str = "tool"; break;
            }
            obj["role"] = role_str;

            if (!content.empty()) {
                obj["content"] = content;
            }

            if (!name.empty()) {
                obj["name"] = name;
            }

            return obj;
        }
    };

    // ============================================
    // 请求配置结构
    // ============================================
    struct request_config {
        // API配置
        string api_url;                     // API基础URL
        string api_key;                     // API密钥
        string model;                       // 模型名称

        // 生成参数
        double temperature = 0.7;           // 温度 (0-2)
        double top_p = 1.0;                 // Top-p采样 (0-1)
        int top_k = -1;                     // Top-k采样 (-1表示禁用)
        int max_tokens = 2048;              // 最大生成tokens
        int n = 1;                          // 生成数量
        bool stream = false;                // 是否流式输出
        std::optional<string> stop;         // 停止词
        double presence_penalty = 0.0;      // 存在惩罚 (-2.0到2.0)
        double frequency_penalty = 0.0;     // 频率惩罚 (-2.0到2.0)
        std::optional<json_object> logit_bias;  // logit偏置
        string user = "";                   // 用户标识

        // 上下文管理
        std::vector<chat_message> messages;  // 对话历史

        // 网络配置
        int timeout_seconds = 30;           // 超时时间(秒)
        int max_retries = 3;                // 最大重试次数
        int retry_delay_ms = 1000;          // 重试延迟(毫秒)

        // HTTP头部
        std::map<string, string> custom_headers;  // 自定义HTTP头

        // 验证配置
        void validate() const {
            if (api_url.empty()) {
                throw std::invalid_argument("API URL cannot be empty");
            }
            if (api_key.empty()) {
                throw std::invalid_argument("API key cannot be empty");
            }
            if (model.empty()) {
                throw std::invalid_argument("Model cannot be empty");
            }
            if (temperature < 0 || temperature > 2) {
                throw std::invalid_argument("Temperature must be between 0 and 2");
            }
            if (top_p < 0 || top_p > 1) {
                throw std::invalid_argument("Top-p must be between 0 and 1");
            }
            if (max_tokens <= 0) {
                throw std::invalid_argument("Max tokens must be positive");
            }
            if (n <= 0) {
                throw std::invalid_argument("n must be positive");
            }
            if (timeout_seconds <= 0) {
                throw std::invalid_argument("Timeout must be positive");
            }
            if (max_retries < 0) {
                throw std::invalid_argument("Max retries cannot be negative");
            }
        }
    };

    // ============================================
    // 响应结构
    // ============================================
    struct response_data {
        error_code error = error_code::success;
        string error_message;
        string content;                    // 主要回复内容
        string model_used;                 // 使用的模型
        int total_tokens = 0;              // 总token数
        int prompt_tokens = 0;             // 提示token数
        int completion_tokens = 0;         // 生成token数
        string finish_reason;              // 结束原因
        string raw_response;               // 原始响应数据
        int http_status_code = 0;          // HTTP状态码
        std::chrono::milliseconds elapsed_time;  // 耗时

        // 检查是否成功
        bool is_success() const {
            return error == error_code::success && http_status_code == 200;
        }
    };

    // ============================================
    // 字符串编码转换工具 (内部实现)
    // ============================================
    namespace encoding_utils {
        // UTF-8 转 UTF-16 (内部使用)
        inline std::wstring utf8_to_utf16(const string& str) {
            if (str.empty()) return L"";

            int size_needed = MultiByteToWideChar(
                CP_UTF8, 0,
                str.c_str(),
                static_cast<int>(str.size()),
                nullptr, 0
            );

            if (size_needed <= 0) return L"";

            std::wstring result(size_needed, 0);
            MultiByteToWideChar(
                CP_UTF8, 0,
                str.c_str(),
                static_cast<int>(str.size()),
                result.data(), size_needed
            );
            return result;
        }

        // UTF-16 转 UTF-8 (内部使用)
        inline string utf16_to_utf8(const std::wstring& wstr) {
            if (wstr.empty()) return "";

            int size_needed = WideCharToMultiByte(
                CP_UTF8, 0,
                wstr.c_str(),
                static_cast<int>(wstr.size()),
                nullptr, 0,
                nullptr, nullptr
            );

            if (size_needed <= 0) return "";

            string result(size_needed, 0);
            WideCharToMultiByte(
                CP_UTF8, 0,
                wstr.c_str(),
                static_cast<int>(wstr.size()),
                result.data(), size_needed,
                nullptr, nullptr
            );
            return result;
        }
    }

    // ============================================
    // URL解析工具
    // ============================================
    namespace url_utils {
        // 解析URL为组件 (UTF-8)
        inline url_components parse_url(const string& url_str) {
            url_components result;

            // 转换为宽字符串进行解析
            std::wstring url_wide = encoding_utils::utf8_to_utf16(url_str);
            if (url_wide.empty()) {
                throw std::invalid_argument("Invalid URL encoding");
            }

            URL_COMPONENTS url_comp = { 0 };
            url_comp.dwStructSize = sizeof(URL_COMPONENTS);

            wchar_t hostname[256] = { 0 };
            wchar_t url_path[2048] = { 0 };

            url_comp.lpszHostName = hostname;
            url_comp.dwHostNameLength = 256;
            url_comp.lpszUrlPath = url_path;
            url_comp.dwUrlPathLength = 2048;

            if (!WinHttpCrackUrl(url_wide.c_str(), static_cast<DWORD>(url_wide.length()), 0, &url_comp)) {
                DWORD error = GetLastError();
                throw std::invalid_argument("Failed to parse URL. WinHttp error: " + std::to_string(error));
            }

            // 转换回UTF-8
            if (url_comp.lpszHostName && url_comp.dwHostNameLength > 0) {
                result.host = encoding_utils::utf16_to_utf8(std::wstring(url_comp.lpszHostName, url_comp.dwHostNameLength));
            }

            if (url_comp.lpszUrlPath && url_comp.dwUrlPathLength > 0) {
                result.path = encoding_utils::utf16_to_utf8(std::wstring(url_comp.lpszUrlPath, url_comp.dwUrlPathLength));
            }
            else {
                result.path = "/";
            }

            result.port = url_comp.nPort ? url_comp.nPort :
                (url_comp.nScheme == INTERNET_SCHEME_HTTPS ? INTERNET_DEFAULT_HTTPS_PORT : INTERNET_DEFAULT_HTTP_PORT);
            result.is_https = (url_comp.nScheme == INTERNET_SCHEME_HTTPS);

            return result;
        }

        // 获取默认端口
        inline INTERNET_PORT get_default_port(bool is_https) {
            return is_https ? INTERNET_DEFAULT_HTTPS_PORT : INTERNET_DEFAULT_HTTP_PORT;
        }
    }

    // ============================================
    // JSON序列化工具
    // ============================================
    namespace json_utils {
        // 转义JSON字符串
        inline string escape_json(const string& str) {
            std::ostringstream ss;
            for (auto c : str) {
                switch (c) {
                case '"': ss << "\\\""; break;
                case '\\': ss << "\\\\"; break;
                case '\b': ss << "\\b"; break;
                case '\f': ss << "\\f"; break;
                case '\n': ss << "\\n"; break;
                case '\r': ss << "\\r"; break;
                case '\t': ss << "\\t"; break;
                default:
                    if (static_cast<unsigned char>(c) < 0x20 || c == 0x7f) {
                        ss << "\\u" << std::hex << std::setw(4) << std::setfill('0')
                            << static_cast<int>(static_cast<unsigned char>(c));
                    }
                    else {
                        ss << c;
                    }
                }
            }
            return ss.str();
        }

        // 序列化值
        inline string serialize_value(const param_value& value) {
            if (std::holds_alternative<std::nullptr_t>(value)) {
                return "null";
            }
            else if (std::holds_alternative<string>(value)) {
                return "\"" + escape_json(std::get<string>(value)) + "\"";
            }
            else if (std::holds_alternative<int>(value)) {
                return std::to_string(std::get<int>(value));
            }
            else if (std::holds_alternative<double>(value)) {
                double d = std::get<double>(value);
                if (std::isnan(d) || std::isinf(d)) {
                    return "null";
                }
                std::ostringstream ss;
                ss << std::fixed << std::setprecision(10) << d;
                string result = ss.str();
                result.erase(result.find_last_not_of('0') + 1, string::npos);
                if (!result.empty() && result.back() == '.') result.pop_back();
                return result;
            }
            else if (std::holds_alternative<bool>(value)) {
                return std::get<bool>(value) ? "true" : "false";
            }
            else if (std::holds_alternative<json_object>(value)) {
                const auto& obj = std::get<json_object>(value);
                if (obj.empty()) return "{}";

                std::ostringstream ss;
                ss << "{";
                bool first = true;
                for (const auto& [key, val] : obj) {
                    if (!first) ss << ",";
                    ss << "\"" << escape_json(key) << "\":\"" << escape_json(val) << "\"";
                    first = false;
                }
                ss << "}";
                return ss.str();
            }
            return "\"\"";
        }

        // 序列化消息数组
        inline string serialize_messages(const std::vector<chat_message>& messages) {
            if (messages.empty()) return "[]";

            std::ostringstream ss;
            ss << "[";
            for (size_t i = 0; i < messages.size(); ++i) {
                if (i > 0) ss << ",";
                ss << serialize_value(messages[i].to_json());
            }
            ss << "]";
            return ss.str();
        }
    }

    // ============================================
    // AI API客户端主类
    // ============================================
    class ai_api_client {
    private:
        HINTERNET h_session = nullptr;
        request_config config;

        bool initialize_session() {
            if (h_session) return true;

            h_session = WinHttpOpen(
                L"AI-API-Client/1.0",
                WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                WINHTTP_NO_PROXY_NAME,
                WINHTTP_NO_PROXY_BYPASS,
                0
            );

            if (!h_session) return false;

            DWORD timeout_ms = static_cast<DWORD>(config.timeout_seconds) * 1000;
            WinHttpSetTimeouts(h_session, timeout_ms, timeout_ms, timeout_ms, timeout_ms);
            return true;
        }

        void cleanup_session() {
            if (h_session) {
                WinHttpCloseHandle(h_session);
                h_session = nullptr;
            }
        }

        error_code perform_http_request(
            const std::string& method_utf8,
            const std::string& path_utf8,
            const string& request_data,
            string& response_data,
            const std::map<string, string>& headers,
            int& http_status_code
        ) {
            if (!initialize_session()) {
                return error_code::network_error;
            }

            url_components url_comp;
            try {
                url_comp = url_utils::parse_url(config.api_url);
            }
            catch (const std::exception& e) {
                std::cerr << "URL parse error: " << e.what() << std::endl;
                return error_code::invalid_parameter;
            }

            HINTERNET h_connect = nullptr;
            HINTERNET h_request = nullptr;
            error_code result = error_code::success;

            try {
                // 转换为宽字符串进行WinHTTP调用
                std::wstring method_w = encoding_utils::utf8_to_utf16(method_utf8);
                std::wstring path_w = encoding_utils::utf8_to_utf16(path_utf8);
                std::wstring host_w = encoding_utils::utf8_to_utf16(url_comp.host);

                h_connect = WinHttpConnect(
                    h_session,
                    host_w.c_str(),
                    url_comp.port,
                    0
                );

                if (!h_connect) {
                    std::cerr << "WinHttpConnect failed: " << GetLastError() << std::endl;
                    result = error_code::network_error;
                    throw std::runtime_error("Connection failed");
                }

                DWORD flags = url_comp.is_https ? WINHTTP_FLAG_SECURE : 0;
                h_request = WinHttpOpenRequest(
                    h_connect,
                    method_w.c_str(),
                    path_w.c_str(),
                    nullptr,
                    WINHTTP_NO_REFERER,
                    WINHTTP_DEFAULT_ACCEPT_TYPES,
                    flags
                );

                if (!h_request) {
                    std::cerr << "WinHttpOpenRequest failed: " << GetLastError() << std::endl;
                    result = error_code::http_error;
                    throw std::runtime_error("Request creation failed");
                }

                // 构建请求头
                std::wostringstream headers_stream;
                headers_stream << L"Authorization: Bearer "
                    << encoding_utils::utf8_to_utf16(config.api_key) << L"\r\n";
                headers_stream << L"Content-Type: application/json\r\n";
                headers_stream << L"Accept: application/json\r\n";

                // 添加自定义头部
                for (const auto& [key, value] : headers) {
                    headers_stream << encoding_utils::utf8_to_utf16(key) << L": "
                        << encoding_utils::utf8_to_utf16(value) << L"\r\n";
                }

                std::wstring headers_str = headers_stream.str();
                if (!WinHttpAddRequestHeaders(
                    h_request,
                    headers_str.c_str(),
                    static_cast<DWORD>(headers_str.length()),
                    WINHTTP_ADDREQ_FLAG_ADD
                )) {
                    std::cerr << "WinHttpAddRequestHeaders failed: " << GetLastError() << std::endl;
                    result = error_code::http_error;
                    throw std::runtime_error("Failed to add request headers");
                }

                // 发送请求
                LPVOID request_body = const_cast<char*>(request_data.c_str());
                DWORD request_size = static_cast<DWORD>(request_data.size());

                if (!WinHttpSendRequest(
                    h_request,
                    WINHTTP_NO_ADDITIONAL_HEADERS,
                    0,
                    request_body,
                    request_size,
                    request_size,
                    0
                )) {
                    DWORD err = GetLastError();
                    std::cerr << "WinHttpSendRequest failed: " << err << std::endl;
                    if (err == 12002) result = error_code::timeout; // ERROR_WINHTTP_TIMEOUT
                    else result = error_code::network_error;
                    throw std::runtime_error("Failed to send request");
                }

                // 接收响应
                if (!WinHttpReceiveResponse(h_request, nullptr)) {
                    DWORD err = GetLastError();
                    std::cerr << "WinHttpReceiveResponse failed: " << err << std::endl;
                    if (err == 12002) result = error_code::timeout; // ERROR_WINHTTP_TIMEOUT
                    else result = error_code::network_error;
                    throw std::runtime_error("Failed to receive response");
                }

                // 获取状态码
                DWORD status_code = 0;
                DWORD status_size = sizeof(status_code);
                if (!WinHttpQueryHeaders(
                    h_request,
                    WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                    WINHTTP_HEADER_NAME_BY_INDEX,
                    &status_code,
                    &status_size,
                    WINHTTP_NO_HEADER_INDEX
                )) {
                    std::cerr << "WinHttpQueryHeaders failed: " << GetLastError() << std::endl;
                    result = error_code::http_error;
                    throw std::runtime_error("Failed to query headers");
                }

                http_status_code = static_cast<int>(status_code);

                // 读取响应数据
                response_data.clear();
                DWORD bytes_read = 0;
                do {
                    char buffer[8192];
                    if (!WinHttpReadData(h_request, buffer, sizeof(buffer), &bytes_read)) {
                        std::cerr << "WinHttpReadData failed: " << GetLastError() << std::endl;
                        break;
                    }

                    if (bytes_read > 0) {
                        response_data.append(buffer, bytes_read);
                    }
                } while (bytes_read > 0);

                // 检查HTTP状态码
                if (http_status_code >= 400) {
                    if (http_status_code == 401) result = error_code::authentication_failed;
                    else if (http_status_code == 404) result = error_code::model_not_found;
                    else if (http_status_code == 429) result = error_code::rate_limit_exceeded;
                    else if (http_status_code >= 500) result = error_code::server_error;
                    else result = error_code::http_error;
                }
                else {
                    result = error_code::success;
                }

            }
            catch (const std::exception& e) {
                if (h_request) WinHttpCloseHandle(h_request);
                if (h_connect) WinHttpCloseHandle(h_connect);
                std::cerr << "HTTP Request Error: " << e.what() << std::endl;
                return result;
            }
            catch (...) {
                if (h_request) WinHttpCloseHandle(h_request);
                if (h_connect) WinHttpCloseHandle(h_connect);
                return result;
            }

            if (h_request) WinHttpCloseHandle(h_request);
            if (h_connect) WinHttpCloseHandle(h_connect);

            return result;
        }

        // 构建JSON请求体
        string build_json_request(const request_config& cfg) const {
            nlohmann::json j;
            j["model"] = cfg.model;

            nlohmann::json arr = nlohmann::json::array();
            
            // 上下文截断逻辑
            // 目标：保持总字符数在一定范围内，防止超出模型上下文限制
            // 策略：保留系统提示词(第一条) + 最近的对话历史
            // 128k token 约为 30-50万英文字符，或 10-20万中文字符
            const size_t MAX_CONTEXT_CHARS = 200000; // 提升至约20万字符，适配128k上下文模型
            
            std::vector<const chat_message*> selected_messages;
            size_t current_chars = 0;
            
            if (!cfg.messages.empty()) {
                // 1. 总是保留系统提示词（通常是第一条）
                if (cfg.messages[0].role == message_role::system) {
                    selected_messages.push_back(&cfg.messages[0]);
                    current_chars += cfg.messages[0].content.length();
                }
                
                // 2. 从后往前添加消息，直到达到限制
                std::vector<const chat_message*> recent_messages;
                for (size_t i = cfg.messages.size(); i > 0; --i) {
                    size_t idx = i - 1;
                    // 跳过已经添加的系统提示词
                    if (idx == 0 && cfg.messages[0].role == message_role::system) continue;
                    
                    const auto& msg = cfg.messages[idx];
                    
                    // 估算新长度，如果超出限制则停止添加
                    if (current_chars + msg.content.length() > MAX_CONTEXT_CHARS) {
                        if (recent_messages.empty()) {
                             // 如果连最后一条都放不下，仍放入以避免空请求（可能会被API拒绝或截断）
                             recent_messages.push_back(&msg);
                        }
                        break; 
                    }
                    
                    recent_messages.push_back(&msg);
                    current_chars += msg.content.length();
                }
                
                // 3. 将最近的消息按正确顺序添加到selected_messages
                for (auto it = recent_messages.rbegin(); it != recent_messages.rend(); ++it) {
                    selected_messages.push_back(*it);
                }
            }

            for (const auto* m_ptr : selected_messages) {
                const auto& m = *m_ptr;
                nlohmann::json obj;
                string role_str;
                switch (m.role) {
                case message_role::system: role_str = "system"; break;
                case message_role::user: role_str = "user"; break;
                case message_role::assistant: role_str = "assistant"; break;
                case message_role::function: role_str = "function"; break;
                case message_role::tool: role_str = "tool"; break;
                }
                obj["role"] = role_str;
                if (!m.content.empty()) obj["content"] = m.content;
                if (!m.name.empty()) obj["name"] = m.name;
                arr.push_back(obj);
            }
            j["messages"] = arr;
            j["temperature"] = cfg.temperature;
            j["top_p"] = cfg.top_p;
            if (cfg.top_k > 0) j["top_k"] = cfg.top_k;
            j["max_tokens"] = cfg.max_tokens;
            j["n"] = cfg.n;
            j["stream"] = cfg.stream;
            if (cfg.stop.has_value()) j["stop"] = cfg.stop.value();
            j["presence_penalty"] = cfg.presence_penalty;
            j["frequency_penalty"] = cfg.frequency_penalty;
            if (!cfg.user.empty()) j["user"] = cfg.user;

            return j.dump();
        }

        // 解析JSON响应
        error_code parse_json_response(const string& json_str, response_data& response) {
            try {
                response.raw_response = json_str;
                auto j = nlohmann::json::parse(json_str);

                if (j.contains("error")) {
                    auto e = j["error"];
                    if (e.contains("message")) response.error_message = e["message"].get<string>();
                    return error_code::http_error;
                }

                if (j.contains("choices") && j["choices"].is_array() && !j["choices"].empty()) {
                    auto c = j["choices"][0];
                    if (c.contains("message") && c["message"].contains("content")) {
                        response.content = c["message"]["content"].get<string>();
                    }
                    else if (c.contains("delta") && c["delta"].contains("content")) {
                        response.content = c["delta"]["content"].get<string>();
                    }
                    if (c.contains("finish_reason")) response.finish_reason = c["finish_reason"].get<string>();
                }

                if (j.contains("model")) response.model_used = j["model"].get<string>();

                if (j.contains("usage")) {
                    auto u = j["usage"];
                    if (u.contains("total_tokens")) response.total_tokens = u["total_tokens"].get<int>();
                    if (u.contains("prompt_tokens")) response.prompt_tokens = u["prompt_tokens"].get<int>();
                    if (u.contains("completion_tokens")) response.completion_tokens = u["completion_tokens"].get<int>();
                }

                return error_code::success;
            }
            catch (const std::exception& e) {
                std::cerr << "JSON parse error: " << e.what() << std::endl;
                return error_code::invalid_json;
            }
            catch (...) {
                return error_code::invalid_json;
            }
        }

        // 获取错误消息
        string get_error_message(error_code code, int http_status = 0, const string& details = "") const {
            std::ostringstream ss;

            switch (code) {
            case error_code::success: ss << "Success"; break;
            case error_code::http_error: ss << "HTTP error"; break;
            case error_code::network_error: ss << "Network connection failed"; break;
            case error_code::timeout: ss << "Request timeout"; break;
            case error_code::invalid_json: ss << "Invalid JSON response"; break;
            case error_code::invalid_parameter: ss << "Invalid parameter"; break;
            case error_code::file_not_found: ss << "File not found"; break;
            case error_code::api_key_missing: ss << "API key is missing"; break;
            case error_code::rate_limit_exceeded: ss << "Rate limit exceeded"; break;
            case error_code::insufficient_quota: ss << "Insufficient quota"; break;
            case error_code::model_not_found: ss << "Model not found"; break;
            case error_code::authentication_failed: ss << "Authentication failed"; break;
            case error_code::server_error: ss << "Server error"; break;
            case error_code::unknown_error: ss << "Unknown error"; break;
            default: ss << "Unspecified error"; break;
            }

            if (http_status > 0 && code == error_code::http_error) {
                ss << " (Status: " << http_status << ")";
            }

            if (!details.empty()) {
                ss << ": " << details;
            }

            return ss.str();
        }

    public:
        // 构造函数
        ai_api_client() = default;
        explicit ai_api_client(const request_config& cfg) : config(cfg) {
            config.validate();
        }

        ~ai_api_client() {
            cleanup_session();
        }

        // 禁止拷贝
        ai_api_client(const ai_api_client&) = delete;
        ai_api_client& operator=(const ai_api_client&) = delete;

        // 移动构造函数
        ai_api_client(ai_api_client&& other) noexcept {
            *this = std::move(other);
        }

        // 移动赋值运算符
        ai_api_client& operator=(ai_api_client&& other) noexcept {
            if (this != &other) {
                cleanup_session();
                h_session = other.h_session;
                config = std::move(other.config);
                other.h_session = nullptr;
            }
            return *this;
        }

        // ============================================
        // 公共接口
        // ============================================

        // 设置配置
        void set_config(const request_config& cfg) {
            cfg.validate();
            config = cfg;
            cleanup_session();  // 重新初始化连接
        }

        // 获取当前配置
        const request_config& get_config() const {
            return config;
        }

        // 发送聊天请求（同步）
        response_data send_chat_request(const request_config& cfg) {
            auto start_time = std::chrono::steady_clock::now();
            response_data response;

            try {
                cfg.validate();

                string request_body = build_json_request(cfg);
                std::map<string, string> headers = cfg.custom_headers;

                auto parsed = url_utils::parse_url(cfg.api_url);
                string path;
                if (parsed.path.empty() || parsed.path == "/") {
                    path = "/chat/completions";
                }
                else if (parsed.path == "/v1" || parsed.path == "/v1/") {
                    path = "/v1/chat/completions";
                }
                else {
                    path = parsed.path;
                }

                // 执行请求（带重试）
                int retry_count = 0;
                error_code last_error = error_code::success;
                int http_status = 0;

                while (retry_count <= cfg.max_retries) {
                    string raw_response;
                    last_error = perform_http_request(
                        "POST",
                        path,
                        request_body,
                        raw_response,
                        headers,
                        http_status
                    );
                    response.raw_response = raw_response;

                    if (last_error == error_code::success && http_status == 200) {
                        auto parse_error = parse_json_response(raw_response, response);
                        if (parse_error == error_code::success) {
                            response.error = error_code::success;
                            response.http_status_code = http_status;
                            break;
                        }
                        else {
                            last_error = parse_error;
                        }
                    }

                    // 检查是否需要重试
                    if (retry_count < cfg.max_retries &&
                        (last_error == error_code::network_error ||
                            last_error == error_code::timeout ||
                            last_error == error_code::rate_limit_exceeded)) {
                        retry_count++;
                        std::cerr << "Retry " << retry_count << "/" << cfg.max_retries
                            << " after error: "
                            << get_error_message(last_error, http_status) << std::endl;

                        std::this_thread::sleep_for(
                            std::chrono::milliseconds(cfg.retry_delay_ms * retry_count)
                        );
                        continue;
                    }

                    break;
                }

                if (last_error != error_code::success || http_status != 200) {
                    response.error = last_error;
                    response.error_message = get_error_message(last_error, http_status);
                    if (!response.raw_response.empty()) {
                        response.error_message += " | Body: " + response.raw_response.substr(0, 512);
                    }
                    response.http_status_code = http_status;
                }

            }
            catch (const std::exception& e) {
                response.error = error_code::unknown_error;
                response.error_message = "Exception: " + string(e.what());
            }
            catch (...) {
                response.error = error_code::unknown_error;
                response.error_message = "Unknown exception";
            }

            response.elapsed_time = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now() - start_time
            );

            return response;
        }

        // 发送聊天请求（使用当前配置）
        response_data send_chat_request() {
            return send_chat_request(config);
        }

        // ============================================
        // 辅助函数
        // ============================================

        // 添加消息到上下文
        void add_message(message_role role, const string& content, const string& name = "") {
            config.messages.emplace_back(role, content, name);
        }

        // 清空上下文
        void clear_context() {
            config.messages.clear();
        }

        // 设置温度
        void set_temperature(double temp) {
            if (temp < 0 || temp > 2) {
                throw std::invalid_argument("Temperature must be between 0 and 2");
            }
            config.temperature = temp;
        }

        // 设置最大tokens
        void set_max_tokens(int max_tokens) {
            if (max_tokens <= 0) {
                throw std::invalid_argument("Max tokens must be positive");
            }
            config.max_tokens = max_tokens;
        }

        // 设置API密钥
        void set_api_key(const string& api_key) {
            if (api_key.empty()) {
                throw std::invalid_argument("API key cannot be empty");
            }
            config.api_key = api_key;
        }

        // 设置模型
        void set_model(const string& model) {
            if (model.empty()) {
                throw std::invalid_argument("Model cannot be empty");
            }
            config.model = model;
        }

        // 设置API URL
        void set_api_url(const string& api_url) {
            if (api_url.empty()) {
                throw std::invalid_argument("API URL cannot be empty");
            }
            config.api_url = api_url;
            cleanup_session();  // 需要重新初始化
        }

        // 设置超时时间
        void set_timeout_seconds(int timeout) {
            if (timeout <= 0) {
                throw std::invalid_argument("Timeout must be positive");
            }
            config.timeout_seconds = timeout;
            cleanup_session();  // 需要重新初始化
        }
    };

} // namespace ai_client