#pragma once
#include <iostream>
#include <fstream>
#include <sstream>
#include <vector>
#include <string>
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <stdexcept>
#include <memory>
#include <array>
#include <cstdio>
#include <map>
#include <thread>
#include <mutex>
#include <atomic>
#include <regex>
#include <chrono>
#include "nlohmann/json.hpp"

// Windows平台专用头文件
#include <windows.h>
#include <shellapi.h>
#include <processthreadsapi.h>
#include <tlhelp32.h>

using json = nlohmann::json;

namespace EditIO {

    /**
     * @brief Ensures string is valid UTF-8. Converts from local encoding if needed.
     * @param input Input string
     * @param force_local_conversion If true, forces conversion from CP_OEMCP/CP_ACP even if input looks like valid UTF-8
     * @return UTF-8 encoded string
     */
    inline std::string ensureUTF8(const std::string& input, bool force_local_conversion = false) {
        if (input.empty()) return {};

        // Helper to convert from specific CP to UTF-8
        auto fromCP = [&](UINT cp) -> std::string {
            int wlen = MultiByteToWideChar(cp, 0, input.c_str(), (int)input.size(), nullptr, 0);
            if (wlen <= 0) return "";
            std::wstring wstr; wstr.resize(wlen);
            MultiByteToWideChar(cp, 0, input.c_str(), (int)input.size(), &wstr[0], wlen);
            
            int ulen = WideCharToMultiByte(CP_UTF8, 0, wstr.c_str(), wlen, nullptr, 0, nullptr, nullptr);
            if (ulen <= 0) return "";
            std::string u8; u8.resize(ulen);
            WideCharToMultiByte(CP_UTF8, 0, wstr.c_str(), wlen, &u8[0], ulen, nullptr, nullptr);
            return u8;
        };

        if (!force_local_conversion) {
            // Check if already valid UTF-8
            int wlen = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, input.c_str(), (int)input.size(), nullptr, 0);
            if (wlen > 0) return input; // Already valid UTF-8
        }

        // Try OEM (Console default)
        std::string result = fromCP(CP_OEMCP);
        if (!result.empty()) return result;

        // Try ACP (System default)
        result = fromCP(CP_ACP);
        if (!result.empty()) return result;

        // Fallback: Sanitize
        std::string safe;
        safe.reserve(input.size());
        for (unsigned char c : input) {
            if (c < 128) safe += c;
            else safe += '?';
        }
        return safe;
    }

    /**
     * @brief Converts std::filesystem::path to UTF-8 string
     * @param path File path
     * @return UTF-8 encoded string
     */
    inline std::string pathToStringUTF8(const std::filesystem::path& path) {
        std::wstring wstr = path.wstring();
        if (wstr.empty()) return "";
        int size_needed = WideCharToMultiByte(CP_UTF8, 0, &wstr[0], (int)wstr.size(), NULL, 0, NULL, NULL);
        std::string strTo(size_needed, 0);
        WideCharToMultiByte(CP_UTF8, 0, &wstr[0], (int)wstr.size(), &strTo[0], size_needed, NULL, NULL);
        return strTo;
    }

    /**
     * @brief Converts UTF-8 string to std::filesystem::path
     * @param utf8 UTF-8 encoded string
     * @return File path
     */
    inline std::filesystem::path stringUTF8ToPath(const std::string& utf8) {
        if (utf8.empty()) return std::filesystem::path();
        int size_needed = MultiByteToWideChar(CP_UTF8, 0, &utf8[0], (int)utf8.size(), NULL, 0);
        std::wstring wstrTo(size_needed, 0);
        MultiByteToWideChar(CP_UTF8, 0, &utf8[0], (int)utf8.size(), &wstrTo[0], size_needed);
        return std::filesystem::path(wstrTo);
    }

    /**
     * @brief Converts UTF-8 string to ANSI (Local CP)
     * @param utf8 UTF-8 encoded string
     * @return ANSI encoded string
     */
    inline std::string stringUTF8ToANSI(const std::string& utf8) {
        if (utf8.empty()) return "";
        int wlen = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), (int)utf8.size(), NULL, 0);
        if (wlen <= 0) return utf8;
        std::wstring wstr(wlen, 0);
        MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), (int)utf8.size(), &wstr[0], wlen);

        int alen = WideCharToMultiByte(CP_ACP, 0, wstr.c_str(), wlen, NULL, 0, NULL, NULL);
        if (alen <= 0) return utf8;
        std::string ansi(alen, 0);
        WideCharToMultiByte(CP_ACP, 0, wstr.c_str(), wlen, &ansi[0], alen, NULL, NULL);
        return ansi;
    }

    /**
     * @brief Converts UTF-8 string to Wide string
     * @param utf8 UTF-8 encoded string
     * @return Wide string
     */
    inline std::wstring stringUTF8ToWide(const std::string& utf8) {
        if (utf8.empty()) return L"";
        int wlen = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), (int)utf8.size(), NULL, 0);
        if (wlen <= 0) return L"";
        std::wstring wstr(wlen, 0);
        MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), (int)utf8.size(), &wstr[0], wlen);
        return wstr;
    }

    /**
     * @brief 文件处理器类，提供文件读写、编辑等基本操作
     */
    class FileHandler {
    private:
        const size_t MAX_READ_LINES = 200;      ///< 最大读取行数
        const size_t MAX_DISPLAY_LINES = 50;    ///< 单次读取的最大行数限制（超过此限制将被截断）
        std::filesystem::path workingDirectory; ///< 工作目录

        /**
         * @brief 检查路径是否在工作目录内（安全限制）
         * @param path 要检查的路径
         * @return true 路径在工作目录内，false 路径越界
         */
        bool isPathWithinWorkingDirectory(const std::filesystem::path& path) {
            try {
                std::filesystem::path canonicalPath = std::filesystem::weakly_canonical(workingDirectory / path);
                std::filesystem::path canonicalWorkingDir = std::filesystem::weakly_canonical(workingDirectory);

                auto canonicalPathStr = canonicalPath.string();
                auto canonicalWorkingDirStr = canonicalWorkingDir.string();

                if (canonicalPathStr.size() < canonicalWorkingDirStr.size()) {
                    return false;
                }

                bool isWithin = (canonicalPathStr.compare(0, canonicalWorkingDirStr.size(), canonicalWorkingDirStr) == 0);

                if (isWithin) {
                    auto relativePath = std::filesystem::relative(canonicalPath, canonicalWorkingDir);
                    std::string relativeStr = relativePath.string();
                    if (relativeStr.find("..") == 0) {
                        return false;
                    }
                }
                return isWithin;
            }
            catch (const std::exception&) {
                return false;
            }
        }

        /**
         * @brief 获取安全路径（确保路径在工作目录内）
         * @param relativePath 相对路径
         * @return 完整的安全路径
         * @throws std::runtime_error 路径越界时抛出异常
         */
        std::filesystem::path getSafePath(const std::string& relativePath) {
            std::filesystem::path relPath = stringUTF8ToPath(relativePath);
            std::filesystem::path fullPath = workingDirectory / relPath;

            if (!isPathWithinWorkingDirectory(relPath)) {
                throw std::runtime_error("Access denied: Path is outside working directory");
            }

            return fullPath;
        }

        /**
         * @brief 读取文件所有行
         * @param filePath 文件路径
         * @param lines 存储读取行的向量
         * @return true 读取成功，false 读取失败
         * @throws std::runtime_error 文件过大或非普通文件时抛出异常
         */
        bool readAllLines(const std::filesystem::path& filePath, std::vector<std::string>& lines) {
            lines.clear();

            if (!std::filesystem::exists(filePath)) {
                return false;
            }

            if (!std::filesystem::is_regular_file(filePath)) {
                throw std::runtime_error("Path is not a regular file");
            }

            if (std::filesystem::file_size(filePath) > 10 * 1024 * 1024) {
                throw std::runtime_error("File too large (>10MB)");
            }

            std::ifstream file(filePath, std::ios::in);
            if (!file.is_open()) {
                return false;
            }

            std::string line;
            while (std::getline(file, line)) {
                lines.push_back(ensureUTF8(line));
            }
            file.close();
            return true;
        }

        /**
         * @brief 写入所有行到文件
         * @param filePath 文件路径
         * @param lines 要写入的行向量
         * @return true 写入成功，false 写入失败
         */
        bool writeAllLines(const std::filesystem::path& filePath, const std::vector<std::string>& lines) {
            std::ofstream file(filePath, std::ios::out | std::ios::trunc);
            if (!file.is_open()) {
                return false;
            }

            for (size_t i = 0; i < lines.size(); ++i) {
                file << lines[i];
                if (i != lines.size() - 1) {
                    file << "\n";
                }
            }
            file.close();
            return true;
        }

        /**
         * @brief 验证行号是否有效
         * @param start 起始行号（从1开始）
         * @param end 结束行号
         * @param totalLines 总行数
         * @return true 行号有效，false 行号无效
         */
        bool validateLineNumbers(int start, int end, size_t totalLines) {
            if (start < 1 || end < 1) return false;
            if (start > static_cast<int>(totalLines) || end > static_cast<int>(totalLines)) return false;
            if (start > end) return false;
            return true;
        }

        /**
         * @brief 调整读取范围，确保在有效范围内
         * @param start 起始行号（引用，会被修改）
         * @param end 结束行号（引用，会被修改）
         * @param totalLines 总行数
         */
        void adjustReadRange(int& start, int& end, size_t totalLines) {
            start = std::fmax(1, start);
            end = std::fmin(static_cast<int>(totalLines), end);

            if (end - start + 1 > static_cast<int>(MAX_DISPLAY_LINES)) {
                end = start + MAX_DISPLAY_LINES - 1;
            }

            end = std::fmin(end, static_cast<int>(totalLines));
        }

    public:
        /**
         * @brief 构造函数，设置工作目录
         * @param workDir 工作目录路径
         */
        explicit FileHandler(const std::string& workDir) {
            setWorkingDirectory(workDir);
        }

        /**
         * @brief 设置工作目录
         * @param workDir 工作目录路径
         * @throws std::runtime_error 路径不是目录时抛出异常
         */
        void setWorkingDirectory(const std::string& workDir) {
            std::filesystem::path dir = stringUTF8ToPath(workDir);

            if (!std::filesystem::exists(dir)) {
                std::filesystem::create_directories(dir);
            }

            if (!std::filesystem::is_directory(dir)) {
                throw std::runtime_error("Path is not a directory: " + workDir);
            }

            workingDirectory = std::filesystem::weakly_canonical(dir);
        }

        /**
         * @brief 获取当前工作目录
         * @return 工作目录字符串
         */
        std::string getWorkingDirectory() const {
            return pathToStringUTF8(workingDirectory);
        }

        /**
         * @brief 处理JSON请求（主入口点）
         * @param jsonRequest JSON格式的请求字符串
         * @return JSON格式的响应字符串
         */
        std::string process(const std::string& jsonRequest) {
            json response;

            try {
                auto request = json::parse(jsonRequest);

                if (!request.contains("action") || !request.contains("file_path")) {
                    response["error"] = "Missing required fields: action and file_path";
                    response["success"] = false;
                    return response.dump();
                }

                std::string action = request["action"];
                std::string filePath = request["file_path"];
                std::filesystem::path safePath = getSafePath(filePath);

                if (action == "get_line_count") {
                    response = getLineCount(safePath.string());
                }
                else if (action == "read_lines") {
                    if (!request.contains("start") || !request.contains("end")) {
                        response["error"] = "Missing start or end parameter";
                        response["success"] = false;
                    }
                    else {
                        int start = request["start"];
                        int end = request["end"];
                        response = readLines(safePath.string(), start, end);
                    }
                }
                else if (action == "modify_lines") {
                    if (!request.contains("start") || !request.contains("end") ||
                        !request.contains("new_content")) {
                        response["error"] = "Missing required parameters for modify";
                        response["success"] = false;
                    }
                    else {
                        int start = request["start"];
                        int end = request["end"];
                        std::vector<std::string> newContent = request["new_content"];
                        response = modifyLines(safePath.string(), start, end, newContent);
                    }
                }
                else if (action == "insert_line") {
                    if (!request.contains("after_line") || !request.contains("content")) {
                        response["error"] = "Missing required parameters for insert";
                        response["success"] = false;
                    }
                    else {
                        int afterLine = request["after_line"];
                        std::vector<std::string> content = request["content"];
                        response = insertLine(safePath.string(), afterLine, content);
                    }
                }
                else if (action == "delete_lines") {
                    if (!request.contains("start") || !request.contains("end")) {
                        response["error"] = "Missing start or end parameter";
                        response["success"] = false;
                    }
                    else {
                        int start = request["start"];
                        int end = request["end"];
                        response = deleteLines(safePath.string(), start, end);
                    }
                }
                else if (action == "search") {
                    if (!request.contains("search_string")) {
                        response["error"] = "Missing search_string parameter";
                        response["success"] = false;
                    }
                    else {
                        std::string searchStr = request["search_string"];
                        int start = request.contains("start") ? request["start"].get<int>() : 1;
                        int end = request.contains("end") ? request["end"].get<int>() : -1;
                        response = searchLines(safePath.string(), searchStr, start, end);
                    }
                }
                else if (action == "create_file") {
                    if (!request.contains("content")) {
                        response["error"] = "Missing content parameter for create_file";
                        response["success"] = false;
                    }
                    else {
                        std::vector<std::string> content;
                        if (request["content"].is_string()) {
                            content.push_back(request["content"]);
                        }
                        else if (request["content"].is_array()) {
                            content = request["content"].get<std::vector<std::string>>();
                        }
                        response = createFile(safePath.string(), content);
                    }
                }
                else if (action == "remove_file") {
                    response = removeFile(safePath.string());
                }
                else if (action == "file_info") {
                    response = getFileInfo(safePath.string());
                }
                else {
                    response["error"] = "Unknown action: " + action;
                    response["success"] = false;
                }
            }
            catch (const json::exception& e) {
                response["error"] = std::string("JSON parse error: ") + e.what();
                response["success"] = false;
            }
            catch (const std::exception& e) {
                response["error"] = std::string("Error: ") + e.what();
                response["success"] = false;
            }

            return response.dump();
        }

        /**
         * @brief 获取文件行数
         * @param filePath 文件路径
         * @return JSON响应
         */
        json getLineCount(const std::string& filePath) {
            json response;

            try {
                std::filesystem::path safePath = getSafePath(filePath);
                std::vector<std::string> lines;
                if (!readAllLines(safePath, lines)) {
                    response["error"] = "Failed to read file";
                    response["success"] = false;
                    return response;
                }

                response["line_count"] = lines.size();
                response["success"] = true;
            }
            catch (const std::exception& e) {
                response["error"] = std::string("Error: ") + e.what();
                response["success"] = false;
            }

            return response;
        }

        /**
         * @brief 读取指定范围的行
         * @param filePath 文件路径
         * @param start 起始行号（从1开始）
         * @param end 结束行号
         * @return JSON响应
         */
        json readLines(const std::string& filePath, int start, int end) {
            json response;

            try {
                std::filesystem::path safePath = getSafePath(filePath);
                std::vector<std::string> lines;
                if (!readAllLines(safePath, lines)) {
                    response["error"] = "Failed to read file";
                    response["success"] = false;
                    return response;
                }

                // 自动纠正倒序读取 (Auto-correct reverse reading)
                if (start > end) std::swap(start, end);

                int requestedEnd = end;
                adjustReadRange(start, end, lines.size());
                
                // 检查是否发生了截断
                bool truncated = (requestedEnd - start + 1 > static_cast<int>(MAX_DISPLAY_LINES));

                if (!validateLineNumbers(start, end, lines.size())) {
                    response["error"] = "Invalid line numbers";
                    response["success"] = false;
                    return response;
                }

                json contentJson = json::array();
                for (int i = start - 1; i < end; ++i) {
                    contentJson.push_back(lines[i]);
                }

                response["start_line"] = start;
                response["end_line"] = end;
                response["content"] = contentJson;
                response["total_lines"] = lines.size();
                response["success"] = true;

                if (truncated) {
                    response["warning"] = "Output truncated. Max lines allowed: " + std::to_string(MAX_DISPLAY_LINES);
                }
            }
            catch (const std::exception& e) {
                response["error"] = std::string("Error: ") + e.what();
                response["success"] = false;
            }

            return response;
        }

        /**
         * @brief 修改指定范围的行
         * @param filePath 文件路径
         * @param start 起始行号
         * @param end 结束行号
         * @param newContent 新内容
         * @return JSON响应
         */
        json modifyLines(const std::string& filePath, int start, int end,
            const std::vector<std::string>& newContent) {
            json response;

            try {
                std::filesystem::path safePath = getSafePath(filePath);
                std::vector<std::string> lines;
                if (!readAllLines(safePath, lines)) {
                    response["error"] = "Failed to read file";
                    response["success"] = false;
                    return response;
                }

                if (!validateLineNumbers(start, end, lines.size())) {
                    response["error"] = "Invalid line numbers";
                    response["success"] = false;
                    return response;
                }

                size_t s = static_cast<size_t>(start - 1);
                size_t e = static_cast<size_t>(end - 1);
                if (s >= lines.size() || e >= lines.size() || e < s) {
                    response["error"] = "Invalid erase range";
                    response["success"] = false;
                    return response;
                }
                lines.erase(lines.begin() + s, lines.begin() + e + 1);
                lines.insert(lines.begin() + s, newContent.begin(), newContent.end());

                if (!writeAllLines(safePath, lines)) {
                    response["error"] = "Failed to write file";
                    response["success"] = false;
                    return response;
                }

                response["modified_start"] = start;
                response["modified_end"] = start + newContent.size() - 1;
                response["success"] = true;
            }
            catch (const std::exception& e) {
                response["error"] = std::string("Error: ") + e.what();
                response["success"] = false;
            }

            return response;
        }

        /**
         * @brief 在指定行后插入内容
         * @param filePath 文件路径
         * @param afterLine 插入位置（在此行之后，0表示在文件开头插入）
         * @param content 要插入的内容
         * @return JSON响应
         */
        json insertLine(const std::string& filePath, int afterLine,
            const std::vector<std::string>& content) {
            json response;

            try {
                std::filesystem::path safePath = getSafePath(filePath);
                std::vector<std::string> lines;
                if (!readAllLines(safePath, lines)) {
                    response["error"] = "Failed to read file";
                    response["success"] = false;
                    return response;
                }

                if (afterLine < 0 || afterLine > static_cast<int>(lines.size())) {
                    response["error"] = "Invalid line number";
                    response["success"] = false;
                    return response;
                }

                lines.insert(lines.begin() + afterLine, content.begin(), content.end());

                if (!writeAllLines(safePath, lines)) {
                    response["error"] = "Failed to write file";
                    response["success"] = false;
                    return response;
                }

                response["inserted_after"] = afterLine;
                response["inserted_lines"] = content.size();
                response["success"] = true;
            }
            catch (const std::exception& e) {
                response["error"] = std::string("Error: ") + e.what();
                response["success"] = false;
            }

            return response;
        }

        /**
         * @brief 删除指定范围的行
         * @param filePath 文件路径
         * @param start 起始行号
         * @param end 结束行号
         * @return JSON响应
         */
        json deleteLines(const std::string& filePath, int start, int end) {
            json response;

            try {
                std::filesystem::path safePath = getSafePath(filePath);
                std::vector<std::string> lines;
                if (!readAllLines(safePath, lines)) {
                    response["error"] = "Failed to read file";
                    response["success"] = false;
                    return response;
                }

                if (!validateLineNumbers(start, end, lines.size())) {
                    response["error"] = "Invalid line numbers";
                    response["success"] = false;
                    return response;
                }

                lines.erase(lines.begin() + start - 1, lines.begin() + end);

                if (!writeAllLines(safePath, lines)) {
                    response["error"] = "Failed to write file";
                    response["success"] = false;
                    return response;
                }

                response["deleted_start"] = start;
                response["deleted_end"] = end;
                response["success"] = true;
            }
            catch (const std::exception& e) {
                response["error"] = std::string("Error: ") + e.what();
                response["success"] = false;
            }

            return response;
        }

        /**
         * @brief 在文件中搜索字符串（支持正则表达式）
         * @param filePath 文件路径
         * @param searchStr 要搜索的字符串（正则表达式）
         * @param start 起始行号（从1开始，默认为1）
         * @param end 结束行号（默认为-1，表示文件末尾）
         * @return JSON响应
         */
        json searchLines(const std::string& filePath, const std::string& searchStr, int start = 1, int end = -1) {
            json response;
            const size_t MAX_SEARCH_RESULTS = 100;

            try {
                std::filesystem::path safePath = getSafePath(filePath);
                std::vector<std::string> lines;
                if (!readAllLines(safePath, lines)) {
                    response["error"] = "Failed to read file";
                    response["success"] = false;
                    return response;
                }

                // 验证和调整范围
                if (start < 1) start = 1;
                if (end == -1 || end > static_cast<int>(lines.size())) end = static_cast<int>(lines.size());
                
                // 如果起始行大于结束行，直接返回空结果（或者可以视为错误）
                if (start > end) {
                     response["search_string"] = searchStr;
                     response["found_count"] = 0;
                     response["found_lines"] = json::array();
                     response["success"] = true;
                     return response;
                }

                json foundLines = json::array();
                std::regex pattern;
                
                try {
                    pattern = std::regex(searchStr);
                } catch (const std::regex_error& e) {
                    response["error"] = "Invalid regular expression: " + std::string(e.what());
                    response["success"] = false;
                    return response;
                }

                int matchCount = 0;
                bool truncated = false;

                for (size_t i = static_cast<size_t>(start) - 1; i < static_cast<size_t>(end); ++i) {
                    if (i >= lines.size()) break;

                    if (std::regex_search(lines[i], pattern)) {
                        if (foundLines.size() < MAX_SEARCH_RESULTS) {
                            foundLines.push_back({
                                {"line_number", i + 1},
                                {"content", lines[i]}
                                });
                        } else {
                            truncated = true;
                        }
                        matchCount++;
                    }
                }

                response["search_string"] = searchStr;
                response["found_count"] = matchCount; // 总匹配数
                response["found_lines"] = foundLines; // 实际返回的行（最多100行）
                response["success"] = true;
                
                if (truncated) {
                    response["warning"] = "Search results truncated. Showing first " + std::to_string(MAX_SEARCH_RESULTS) + " matches.";
                }
            }
            catch (const std::exception& e) {
                response["error"] = std::string("Error: ") + e.what();
                response["success"] = false;
            }

            return response;
        }

        /**
         * @brief 创建新文件
         * @param filePath 文件路径
         * @param content 文件内容
         * @return JSON响应
         */
        json createFile(const std::string& filePath, const std::vector<std::string>& content) {
            json response;

            try {
                std::filesystem::path safePath = getSafePath(filePath);

                if (std::filesystem::exists(safePath)) {
                    response["error"] = "File already exists";
                    response["success"] = false;
                    return response;
                }

                std::filesystem::create_directories(safePath.parent_path());

                if (!writeAllLines(safePath, content)) {
                    response["error"] = "Failed to create file";
                    response["success"] = false;
                    return response;
                }

                response["file_path"] = pathToStringUTF8(safePath);
                response["created"] = true;
                response["success"] = true;
            }
            catch (const std::exception& e) {
                response["error"] = std::string("Error: ") + e.what();
                response["success"] = false;
            }

            return response;
        }

        /**
         * @brief 删除文件
         * @param filePath 文件路径
         * @return JSON响应
         */
        json removeFile(const std::string& filePath) {
            json response;

            try {
                std::filesystem::path safePath = getSafePath(filePath);

                if (!std::filesystem::exists(safePath)) {
                    response["error"] = "File does not exist";
                    response["success"] = false;
                    return response;
                }

                if (!std::filesystem::is_regular_file(safePath)) {
                    response["error"] = "Path is not a regular file";
                    response["success"] = false;
                    return response;
                }

                if (!std::filesystem::remove(safePath)) {
                    response["error"] = "Failed to remove file";
                    response["success"] = false;
                    return response;
                }

                response["file_path"] = pathToStringUTF8(safePath);
                response["removed"] = true;
                response["success"] = true;
            }
            catch (const std::exception& e) {
                response["error"] = std::string("Error: ") + e.what();
                response["success"] = false;
            }

            return response;
        }

        /**
         * @brief 获取文件信息
         * @param filePath 文件路径
         * @return JSON响应
         */
        json getFileInfo(const std::string& filePath) {
            json response;

            try {
                std::filesystem::path safePath = getSafePath(filePath);

                if (!std::filesystem::exists(safePath)) {
                    response["error"] = "File does not exist";
                    response["success"] = false;
                    return response;
                }

                response["exists"] = true;
                response["file_path"] = pathToStringUTF8(safePath);
                response["file_name"] = pathToStringUTF8(safePath.filename());
                response["parent_path"] = pathToStringUTF8(safePath.parent_path());

                if (std::filesystem::is_regular_file(safePath)) {
                    response["file_type"] = "regular_file";
                    response["file_size"] = std::filesystem::file_size(safePath);
                    response["last_write_time"] = std::filesystem::last_write_time(safePath).time_since_epoch().count();
                }
                else if (std::filesystem::is_directory(safePath)) {
                    response["file_type"] = "directory";
                }
                else {
                    response["file_type"] = "other";
                }

                response["success"] = true;
            }
            catch (const std::exception& e) {
                response["error"] = std::string("Error: ") + e.what();
                response["success"] = false;
            }

            return response;
        }
    };

    /**
     * @brief CMD通道类，用于管理持久化的CMD进程
     */
    class CmdChannel {
    private:
        HANDLE hChildStdinRd;    ///< 子进程标准输入读句柄
        HANDLE hChildStdinWr;    ///< 子进程标准输入写句柄
        HANDLE hChildStdoutRd;   ///< 子进程标准输出读句柄
        HANDLE hChildStdoutWr;   ///< 子进程标准输出写句柄
        HANDLE hChildProcess;    ///< 子进程句柄
        PROCESS_INFORMATION pi;  ///< 进程信息
        std::string channelId;   ///< 通道ID
        bool isActive;           ///< 通道是否活动
        std::recursive_mutex channelMutex; ///< 通道互斥锁
        std::filesystem::path workingDirectory; ///< 工作目录

    public:
        /**
         * @brief 构造函数
         * @param id 通道ID
         * @param workDir 工作目录
         */
        CmdChannel(const std::string& id, const std::filesystem::path& workDir)
            : channelId(id), isActive(false), workingDirectory(workDir) {
            hChildStdinRd = hChildStdinWr = hChildStdoutRd = hChildStdoutWr = NULL;
            hChildProcess = NULL;
            memset(&pi, 0, sizeof(PROCESS_INFORMATION));
        }

        /**
         * @brief 析构函数，自动清理资源
         */
        ~CmdChannel() {
            close();
        }

        /**
         * @brief 打开CMD通道
         * @return true 打开成功，false 打开失败
         */
        bool open() {
            std::lock_guard<std::recursive_mutex> lock(channelMutex);

            if (isActive) {
                return true; // 已经打开
            }

            SECURITY_ATTRIBUTES saAttr;
            saAttr.nLength = sizeof(SECURITY_ATTRIBUTES);
            saAttr.bInheritHandle = TRUE;
            saAttr.lpSecurityDescriptor = NULL;

            // 创建标准输入管道
            if (!CreatePipe(&hChildStdinRd, &hChildStdinWr, &saAttr, 0)) {
                return false;
            }

            // 创建标准输出管道
            if (!CreatePipe(&hChildStdoutRd, &hChildStdoutWr, &saAttr, 0)) {
                CloseHandle(hChildStdinRd);
                CloseHandle(hChildStdinWr);
                return false;
            }

            // 设置管道句柄不可继承（父进程端）
            SetHandleInformation(hChildStdinWr, HANDLE_FLAG_INHERIT, 0);
            SetHandleInformation(hChildStdoutRd, HANDLE_FLAG_INHERIT, 0);

            STARTUPINFO si;
            ZeroMemory(&si, sizeof(STARTUPINFO));
            si.cb = sizeof(STARTUPINFO);
            si.hStdError = hChildStdoutWr;
            si.hStdOutput = hChildStdoutWr;
            si.hStdInput = hChildStdinRd;
            si.dwFlags |= STARTF_USESTDHANDLES;

            ZeroMemory(&pi, sizeof(PROCESS_INFORMATION));

            // 构建命令行
            std::string cmdLine = "cmd.exe /K";

            // 创建工作目录字符串
            std::wstring workDirW = std::filesystem::path(workingDirectory).wstring();
            std::wstring cmdLineW = std::wstring(cmdLine.begin(), cmdLine.end());

            // 创建进程
            BOOL success = CreateProcess(
                NULL,                      // 应用程序名
                const_cast<LPWSTR>(cmdLineW.c_str()), // 命令行
                NULL,                      // 进程安全属性
                NULL,                      // 线程安全属性
                TRUE,                      // 句柄继承
                CREATE_NO_WINDOW,          // 创建标志
                NULL,                      // 环境变量
                workDirW.c_str(),          // 工作目录
                &si,                       // STARTUPINFO
                &pi                        // PROCESS_INFORMATION
            );

            if (!success) {
                CloseHandle(hChildStdinRd);
                CloseHandle(hChildStdinWr);
                CloseHandle(hChildStdoutRd);
                CloseHandle(hChildStdoutWr);
                return false;
            }

            // 关闭不需要的子进程端句柄
            CloseHandle(hChildStdinRd);
            CloseHandle(hChildStdoutWr);

            hChildProcess = pi.hProcess;
            isActive = true;

            // 等待CMD初始化
            Sleep(100);

            // 设置 UTF-8 编码
            executeCommand("chcp 65001 > nul", false);

            // 发送初始命令设置工作目录
            std::string initCmd = "cd /d \"" + workingDirectory.string() + "\"\r\n";
            executeCommand(initCmd, false); // 不等待输出

            return true;
        }

        /**
         * @brief 关闭CMD通道
         */
        void close() {
            std::lock_guard<std::recursive_mutex> lock(channelMutex);

            if (!isActive) return;

            // 发送退出命令
            std::string exitCmd = "exit\r\n";
            DWORD bytesWritten;
            WriteFile(hChildStdinWr, exitCmd.c_str(), (DWORD)exitCmd.length(), &bytesWritten, NULL);

            // 等待进程结束
            WaitForSingleObject(pi.hProcess, 5000);

            // 关闭句柄
            if (hChildStdinWr != NULL) CloseHandle(hChildStdinWr);
            if (hChildStdoutRd != NULL) CloseHandle(hChildStdoutRd);
            if (pi.hProcess != NULL) CloseHandle(pi.hProcess);
            if (pi.hThread != NULL) CloseHandle(pi.hThread);

            isActive = false;
        }

        /**
         * @brief 执行命令
         * @param command 要执行的命令
         * @param waitForOutput 是否等待输出
         * @return 命令输出
         */
        std::string executeCommand(const std::string& command, bool waitForOutput = true) {
            std::lock_guard<std::recursive_mutex> lock(channelMutex);

            if (!isActive) {
                return "Error: Channel is not active";
            }

            std::string fullCommand = command;
            std::string sentinel = "CMD_END_" + std::to_string(GetTickCount64());

            if (waitForOutput) {
                // (command) & echo sentinel
                fullCommand = "(" + fullCommand + ") & echo " + sentinel;
            }

            if (!fullCommand.empty() && fullCommand.back() != '\n') {
                fullCommand += "\r\n";
            }

            // 写入命令
            DWORD bytesWritten;
            if (!WriteFile(hChildStdinWr, fullCommand.c_str(), (DWORD)fullCommand.length(), &bytesWritten, NULL)) {
                return "Error: Failed to write command";
            }

            if (!waitForOutput) {
                return "Command sent";
            }

            // 读取输出
            std::string output;
            char buffer[4096];
            DWORD bytesRead;
            
            auto lastReadTime = std::chrono::steady_clock::now();
            
            while (true) {
                DWORD totalBytesAvailable = 0;
                if (!PeekNamedPipe(hChildStdoutRd, NULL, 0, NULL, &totalBytesAvailable, NULL)) {
                    isActive = false;
                    return output + "\n[Error: Pipe broken]";
                }

                if (totalBytesAvailable > 0) {
                    if (ReadFile(hChildStdoutRd, buffer, sizeof(buffer) - 1, &bytesRead, NULL) && bytesRead > 0) {
                        buffer[bytesRead] = '\0';
                        output += buffer;
                        lastReadTime = std::chrono::steady_clock::now();

                        size_t found = output.find(sentinel);
                        if (found != std::string::npos) {
                            output = output.substr(0, found);
                            while (!output.empty() && (output.back() == '\r' || output.back() == '\n')) {
                                output.pop_back();
                            }
                            break;
                        }
                    }
                }
                else {
                    DWORD exitCode;
                    if (GetExitCodeProcess(hChildProcess, &exitCode) && exitCode != STILL_ACTIVE) {
                        isActive = false;
                        return output + "\n[Process terminated]";
                    }
                    
                    Sleep(10);
                }
            }

            return output;
        }

        /**
         * @brief 获取通道ID
         * @return 通道ID
         */
        std::string getId() const { return channelId; }

        /**
         * @brief 检查通道是否活动
         * @return true 通道活动，false 通道不活动
         */
        bool isChannelActive() const { return isActive; }

        /**
         * @brief 获取工作目录
         * @return 工作目录
         */
        std::string getWorkingDirectory() const { return pathToStringUTF8(workingDirectory); }

        /**
         * @brief 设置工作目录
         * @param dir 新工作目录
         */
        void setWorkingDirectory(const std::string& dir) {
            workingDirectory = stringUTF8ToPath(dir);

            if (isActive) {
                std::string cmd = "cd /d \"" + workingDirectory.string() + "\"";
                executeCommand(cmd);
            }
        }
    };

    /**
     * @brief CMD执行器类，支持持久化通道
     */
    class CmdExecutor {
    private:
        std::filesystem::path workingDirectory; ///< 工作目录
        bool requireAdminDefault = false;       ///< 默认是否需要管理员权限
        std::map<std::string, std::shared_ptr<CmdChannel>> channels; ///< CMD通道映射表
        std::mutex channelsMutex;               ///< 通道映射表互斥锁
        int nextChannelId = 1;                  ///< 下一个通道ID

        /**
         * @brief 转换为小写
         * @param s 输入字符串
         * @return 小写字符串
         */
        std::string toLower(std::string s) {
            std::transform(s.begin(), s.end(), s.begin(),
                [](unsigned char c) { return std::tolower(c); });
            return s;
        }

        /**
         * @brief 去除字符串两端空白字符
         * @param s 输入字符串
         * @return 修剪后的字符串
         */
        std::string trim(const std::string& s) {
            size_t start = s.find_first_not_of(" \t\r\n");
            if (start == std::string::npos) return "";
            size_t end = s.find_last_not_of(" \t\r\n");
            return s.substr(start, end - start + 1);
        }

        /**
         * @brief 去除字符串引号
         * @param s 输入字符串
         * @return 去除引号后的字符串
         */
        std::string unquote(const std::string& s) {
            if (s.size() >= 2 && ((s.front() == '"' && s.back() == '"') || (s.front() == '\'' && s.back() == '\''))) {
                return s.substr(1, s.size() - 2);
            }
            return s;
        }

        /**
         * @brief 检查命令是否安全
         * @param command 要检查的命令
         * @return true 命令安全，false 命令危险
         */
        bool isCommandSafe(const std::string& command) {
            std::string lowerCmd = toLower(command);
            bool inSingle = false, inDouble = false;

            for (size_t i = 0; i < lowerCmd.size(); ++i) {
                char c = lowerCmd[i];
                if (c == '"' && !inSingle) { inDouble = !inDouble; continue; }
                if (c == '\'' && !inDouble) { inSingle = !inSingle; continue; }

                if (!inSingle && !inDouble) {
                    if (c == ';' || c == '`') return false; // Allowed pipe |
                    if (c == '>') return false;
                    if (c == '<') return false;
                    if (c == '$' && i + 1 < lowerCmd.size() && lowerCmd[i + 1] == '(') return false;
                    if (c == '&') {
                        bool leftAmp = (i > 0 && lowerCmd[i - 1] == '&');
                        bool rightAmp = (i + 1 < lowerCmd.size() && lowerCmd[i + 1] == '&');
                        if (!(leftAmp || rightAmp)) return false;
                    }
                }
            }

            const std::vector<std::string> destructive = { "rm ", "del ", "format ", "mkfs", "dd ", "shutdown", "reboot", "poweroff", "sudo ", "su ", "chmod 777" };
            for (const auto& pat : destructive) {
                size_t pos = 0;
                while ((pos = lowerCmd.find(pat, pos)) != std::string::npos) {
                    bool is_start = (pos == 0);
                    char prev_char = is_start ? 0 : lowerCmd[pos - 1];

                    // 1. Check if it's part of another word (e.g. "farm " matching "rm ")
                    // Only applicable if pattern starts with a letter
                    if (!is_start && isalpha(static_cast<unsigned char>(prev_char)) && isalpha(static_cast<unsigned char>(pat[0]))) {
                        pos += 1;
                        continue;
                    }

                    // 2. Special case for "-format"
                    if (pat == "format " && !is_start && prev_char == '-') {
                        pos += 1;
                        continue;
                    }

                    return false;
                }
            }
            return true;
        }

        bool isPowerShellCommand(const std::string& command) {
            std::string t = trim(command);
            std::string l = toLower(t);
            return l.rfind("powershell", 0) == 0 || l.rfind("powershell.exe", 0) == 0 || l.rfind("pwsh", 0) == 0 || l.rfind("pwsh.exe", 0) == 0;
        }

        bool executePowerShellDirect(const std::string& command, std::string& output, int& exitCode) {
            SECURITY_ATTRIBUTES sa{};
            sa.nLength = sizeof(SECURITY_ATTRIBUTES);
            sa.bInheritHandle = TRUE;
            sa.lpSecurityDescriptor = NULL;

            HANDLE hStdOutRd = NULL;
            HANDLE hStdOutWr = NULL;
            if (!CreatePipe(&hStdOutRd, &hStdOutWr, &sa, 0)) {
                return false;
            }
            SetHandleInformation(hStdOutRd, HANDLE_FLAG_INHERIT, 0);

            STARTUPINFOW si{};
            si.cb = sizeof(STARTUPINFOW);
            si.hStdOutput = hStdOutWr;
            si.hStdError = hStdOutWr;
            si.dwFlags |= STARTF_USESTDHANDLES;

            PROCESS_INFORMATION pi{};

            std::wstring workDirW = std::filesystem::path(workingDirectory).wstring();
            std::wstring cmdLineW = stringUTF8ToWide(command);

            BOOL ok = CreateProcessW(
                NULL,
                cmdLineW.empty() ? NULL : &cmdLineW[0],
                NULL,
                NULL,
                TRUE,
                CREATE_NO_WINDOW,
                NULL,
                workDirW.empty() ? NULL : workDirW.c_str(),
                &si,
                &pi
            );

            if (!ok) {
                CloseHandle(hStdOutRd);
                CloseHandle(hStdOutWr);
                return false;
            }

            CloseHandle(hStdOutWr);

            std::string buf;
            char tmp[4096];
            DWORD readBytes = 0;
            for (;;) {
                BOOL r = ReadFile(hStdOutRd, tmp, sizeof(tmp), &readBytes, NULL);
                if (!r || readBytes == 0) {
                    DWORD err = GetLastError();
                    if (err == ERROR_BROKEN_PIPE) break;
                    Sleep(50);
                    continue;
                }
                buf.append(tmp, tmp + readBytes);
                Sleep(10);
            }

            WaitForSingleObject(pi.hProcess, 60000);
            DWORD code = 0;
            GetExitCodeProcess(pi.hProcess, &code);
            exitCode = static_cast<int>(code);

            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
            CloseHandle(hStdOutRd);

            output = ensureUTF8(buf, true);
            return true;
        }

        /**
         * @brief 使用 CreateProcessW 执行 cmd 命令，避免 _popen 的 CRT 崩溃问题
         */
        bool executeCmdDirect(const std::string& command, std::string& output, int& exitCode) {
            SECURITY_ATTRIBUTES sa;
            sa.nLength = sizeof(SECURITY_ATTRIBUTES);
            sa.bInheritHandle = TRUE;
            sa.lpSecurityDescriptor = NULL;

            HANDLE hStdOutRd = NULL;
            HANDLE hStdOutWr = NULL;

            if (!CreatePipe(&hStdOutRd, &hStdOutWr, &sa, 0)) {
                return false;
            }

            SetHandleInformation(hStdOutRd, HANDLE_FLAG_INHERIT, 0);

            STARTUPINFOW si = { 0 };
            si.cb = sizeof(STARTUPINFOW);
            si.dwFlags |= STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
            si.hStdOutput = hStdOutWr;
            si.hStdError = hStdOutWr;
            si.wShowWindow = SW_HIDE; // 隐藏窗口

            PROCESS_INFORMATION pi = { 0 };

            // 构建命令：cmd.exe /S /C "command"
            // /S 启用后，如果是 cmd /S /C "string"，则首尾引号被剥离
            std::wstring cmdLineW = L"cmd.exe /S /C \"" + stringUTF8ToWide(command) + L"\"";
            std::wstring workDirW = stringUTF8ToWide(getWorkingDirectory());

            BOOL success = CreateProcessW(
                NULL,
                &cmdLineW[0],
                NULL,
                NULL,
                TRUE,
                CREATE_NO_WINDOW,
                NULL,
                workDirW.empty() ? NULL : workDirW.c_str(),
                &si,
                &pi
            );

            // Close write end of pipe immediately so ReadFile doesn't hang
            CloseHandle(hStdOutWr);

            if (!success) {
                CloseHandle(hStdOutRd);
                return false;
            }

            // 读取输出
            std::string buf;
            char tmp[4096];
            DWORD readBytes = 0;
            while (true) {
                BOOL r = ReadFile(hStdOutRd, tmp, sizeof(tmp), &readBytes, NULL);
                if (!r || readBytes == 0) break;
                buf.append(tmp, tmp + readBytes);
            }

            WaitForSingleObject(pi.hProcess, 60000); // 1 minute timeout
            DWORD code = 0;
            GetExitCodeProcess(pi.hProcess, &code);
            exitCode = static_cast<int>(code);

            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
            CloseHandle(hStdOutRd);

            output = ensureUTF8(buf, true);
            return true;
        }

        /**
         * @brief 执行单次命令（不使用通道）
         * @param command 要执行的命令
         * @param output 命令输出
         * @param exitCode 退出码
         * @return true 执行成功，false 执行失败
         */
        bool executeSingleCommand(const std::string& command, std::string& output, int& exitCode) {
            if (isPowerShellCommand(command)) {
                return executePowerShellDirect(command, output, exitCode);
            }

            // 使用 executeCmdDirect 替代 _popen，解决 Release 模式下的崩溃问题
            return executeCmdDirect(command, output, exitCode);
        }

    public:
        /**
         * @brief 构造函数
         * @param workDir 工作目录
         */
        explicit CmdExecutor(const std::string& workDir) {
            setWorkingDirectory(workDir);
        }

        /**
         * @brief 析构函数，清理所有通道
         */
        ~CmdExecutor() {
            std::lock_guard<std::mutex> lock(channelsMutex);
            channels.clear(); // 自动调用每个通道的析构函数
        }

        /**
         * @brief 设置工作目录
         * @param workDir 工作目录路径
         * @throws std::runtime_error 路径不是目录时抛出异常
         */
        void setWorkingDirectory(const std::string& workDir) {
            std::filesystem::path dir = stringUTF8ToPath(workDir);

            if (!std::filesystem::exists(dir)) {
                std::filesystem::create_directories(dir);
            }

            if (!std::filesystem::is_directory(dir)) {
                throw std::runtime_error("Path is not a directory: " + workDir);
            }

            workingDirectory = std::filesystem::weakly_canonical(dir);
        }

        /**
         * @brief 获取工作目录
         * @return 工作目录字符串
         */
        std::string getWorkingDirectory() const {
            return pathToStringUTF8(workingDirectory);
        }

        /**
         * @brief 创建新的CMD通道
         * @param channelId 通道ID（可选，为空时自动生成）
         * @return 通道ID，空字符串表示创建失败
         */
        std::string createChannel(const std::string& channelId = "") {
            std::lock_guard<std::mutex> lock(channelsMutex);

            std::string id = channelId;
            if (id.empty()) {
                id = "channel_" + std::to_string(nextChannelId++);
            }

            // 检查通道是否已存在
            if (channels.find(id) != channels.end()) {
                return ""; // 通道已存在
            }

            // 创建新通道
            auto channel = std::make_shared<CmdChannel>(id, workingDirectory);
            if (!channel->open()) {
                return ""; // 打开失败
            }

            channels[id] = channel;
            return id;
        }

        /**
         * @brief 关闭CMD通道
         * @param channelId 通道ID
         * @return true 关闭成功，false 通道不存在
         */
        bool closeChannel(const std::string& channelId) {
            std::lock_guard<std::mutex> lock(channelsMutex);

            auto it = channels.find(channelId);
            if (it == channels.end()) {
                return false;
            }

            channels.erase(it);
            return true;
        }

        /**
         * @brief 通过通道执行命令
         * @param channelId 通道ID
         * @param command 要执行的命令
         * @param waitForOutput 是否等待输出
         * @return JSON响应
         */
        json executeViaChannel(const std::string& channelId, const std::string& command, bool waitForOutput = true) {
            json response;

            try {
                std::lock_guard<std::mutex> lock(channelsMutex);

                auto it = channels.find(channelId);
                if (it == channels.end()) {
                    response["error"] = "Channel not found: " + channelId;
                    response["success"] = false;
                    return response;
                }

                if (!it->second->isChannelActive()) {
                    response["error"] = "Channel is not active: " + channelId;
                    response["success"] = false;
                    return response;
                }

                // 执行命令
                std::string output = it->second->executeCommand(command, waitForOutput);

                response["channel_id"] = channelId;
                response["command"] = command;
                response["output"] = ensureUTF8(output, true);
                response["wait_for_output"] = waitForOutput;
                response["success"] = true;
            }
            catch (const std::exception& e) {
                response["error"] = std::string("Error executing via channel: ") + e.what();
                response["success"] = false;
            }

            return response;
        }

        /**
         * @brief 获取通道信息
         * @param channelId 通道ID（可选，为空时返回所有通道）
         * @return JSON响应
         */
        json getChannelInfo(const std::string& channelId = "") {
            json response;

            try {
                std::lock_guard<std::mutex> lock(channelsMutex);

                json channelsJson = json::array();

                if (channelId.empty()) {
                    // 返回所有通道信息
                    for (const auto& pair : channels) {
                        json channelInfo;
                        channelInfo["channel_id"] = pair.first;
                        channelInfo["active"] = pair.second->isChannelActive();
                        channelInfo["working_directory"] = pair.second->getWorkingDirectory();
                        channelsJson.push_back(channelInfo);
                    }

                    response["channel_count"] = channels.size();
                }
                else {
                    // 返回指定通道信息
                    auto it = channels.find(channelId);
                    if (it == channels.end()) {
                        response["error"] = "Channel not found: " + channelId;
                        response["success"] = false;
                        return response;
                    }

                    json channelInfo;
                    channelInfo["channel_id"] = it->first;
                    channelInfo["active"] = it->second->isChannelActive();
                    channelInfo["working_directory"] = it->second->getWorkingDirectory();
                    channelsJson.push_back(channelInfo);
                }

                response["channels"] = channelsJson;
                response["success"] = true;
            }
            catch (const std::exception& e) {
                response["error"] = std::string("Error getting channel info: ") + e.what();
                response["success"] = false;
            }

            return response;
        }

        /**
         * @brief 执行单次命令
         * @param command 要执行的命令
         * @return JSON响应
         */
        json executeCommand(const std::string& command) {
            json response;

            try {
                if (requireAdminDefault) {
                    HANDLE hToken = nullptr;
                    BOOL elevated = FALSE;
                    if (OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &hToken)) {
                        TOKEN_ELEVATION elev{};
                        DWORD size = 0;
                        if (GetTokenInformation(hToken, TokenElevation, &elev, sizeof(elev), &size)) {
                            elevated = elev.TokenIsElevated;
                        }
                        CloseHandle(hToken);
                    }
                    if (!elevated) {
                        response["error"] = "Admin required: process not elevated";
                        response["success"] = false;
                        return response;
                    }
                }

                if (!isCommandSafe(command)) {
                    response["error"] = "Command contains dangerous patterns";
                    response["success"] = false;
                    return response;
                }

                // 执行命令
                std::string output;
                int exitCode = 0;

                if (!executeSingleCommand(command, output, exitCode)) {
                    response["error"] = "Failed to execute command";
                    response["success"] = false;
                    return response;
                }

                response["command"] = command;
                response["output"] = output;
                response["exit_code"] = exitCode;
                response["success"] = (exitCode == 0);

                if (!response["success"]) {
                    response["error"] = "Command exited with non-zero code: " + std::to_string(exitCode);
                }
            }
            catch (const std::exception& e) {
                response["error"] = std::string("Error executing command: ") + e.what();
                response["success"] = false;
            }

            return response;
        }

        /**
         * @brief 处理JSON请求（主入口点）
         * @param jsonRequest JSON格式的请求字符串
         * @return JSON格式的响应字符串
         */
        std::string process(const std::string& jsonRequest) {
            json response;

            try {
                auto request = json::parse(jsonRequest);

                if (!request.contains("action")) {
                    response["error"] = "Missing required field: action";
                    response["success"] = false;
                    return response.dump();
                }

                std::string action = request["action"];

                // 处理通道相关操作
                if (action == "channel_create") {
                    std::string channelId = "";
                    if (request.contains("channel_id")) {
                        channelId = request["channel_id"];
                    }

                    std::string newChannelId = createChannel(channelId);
                    if (newChannelId.empty()) {
                        response["error"] = "Failed to create channel";
                        response["success"] = false;
                    }
                    else {
                        response["channel_id"] = newChannelId;
                        response["success"] = true;
                    }
                }
                else if (action == "channel_close") {
                    if (!request.contains("channel_id")) {
                        response["error"] = "Missing required field: channel_id";
                        response["success"] = false;
                    }
                    else {
                        std::string channelId = request["channel_id"];
                        bool success = closeChannel(channelId);
                        response["closed"] = success;
                        response["success"] = success;
                        if (!success) {
                            response["error"] = "Channel not found: " + channelId;
                        }
                    }
                }
                else if (action == "channel_execute") {
                    if (!request.contains("channel_id") || !request.contains("command")) {
                        response["error"] = "Missing required fields: channel_id and command";
                        response["success"] = false;
                    }
                    else {
                        std::string channelId = request["channel_id"];
                        std::string command = request["command"];
                        bool waitForOutput = true;
                        if (request.contains("wait_for_output")) {
                            waitForOutput = request["wait_for_output"];
                        }
                        response = executeViaChannel(channelId, command, waitForOutput);
                    }
                }
                else if (action == "channel_info") {
                    std::string channelId = "";
                    if (request.contains("channel_id")) {
                        channelId = request["channel_id"];
                    }
                    response = getChannelInfo(channelId);
                }
                else if (action == "channel_list") {
                    response = getChannelInfo(""); // 获取所有通道信息
                }
                else if (action == "execute") {
                    if (!request.contains("command")) {
                        response["error"] = "Missing required field: command";
                        response["success"] = false;
                    }
                    else {
                        std::string command = request["command"];
                        response = executeCommand(command);
                    }
                }
                else if (action == "get_admin_status") {
                    HANDLE hToken = nullptr;
                    BOOL elevated = FALSE;
                    if (OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &hToken)) {
                        TOKEN_ELEVATION elev{};
                        DWORD size = 0;
                        if (GetTokenInformation(hToken, TokenElevation, &elev, sizeof(elev), &size)) {
                            elevated = elev.TokenIsElevated;
                        }
                        CloseHandle(hToken);
                    }
                    response["is_elevated"] = (elevated != FALSE);
                    response["require_admin_default"] = requireAdminDefault;
                    response["success"] = true;
                }
                else if (action == "set_require_admin_default") {
                    if (!request.contains("enabled")) {
                        response["error"] = "Missing required field: enabled";
                        response["success"] = false;
                    }
                    else {
                        requireAdminDefault = request["enabled"].get<bool>();
                        response["require_admin_default"] = requireAdminDefault;
                        response["success"] = true;
                    }
                }
                else if (action == "elevate_self") {
                    wchar_t exePath[MAX_PATH];
                    if (GetModuleFileNameW(nullptr, exePath, MAX_PATH) == 0) {
                        response["error"] = "Failed to get executable path";
                        response["success"] = false;
                    }
                    else {
                        std::wstring workDirW = std::filesystem::path(workingDirectory).wstring();
                        HINSTANCE res = ShellExecuteW(nullptr, L"runas", exePath, nullptr, workDirW.c_str(), SW_SHOWNORMAL);
                        if ((INT_PTR)res <= 32) {
                            response["error"] = "Elevation request denied or failed";
                            response["success"] = false;
                        }
                        else {
                            response["message"] = "Elevated instance started";
                            response["success"] = true;
                        }
                    }
                }
                else if (action == "grant_workspace_admin_acl") {
                    HANDLE hToken = nullptr;
                    BOOL elevated = FALSE;
                    if (OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &hToken)) {
                        TOKEN_ELEVATION elev{};
                        DWORD size = 0;
                        if (GetTokenInformation(hToken, TokenElevation, &elev, sizeof(elev), &size)) {
                            elevated = elev.TokenIsElevated;
                        }
                        CloseHandle(hToken);
                    }
                    if (!elevated) {
                        response["error"] = "Admin required for ACL grant";
                        response["success"] = false;
                    }
                    else {
                        std::string cmd = "icacls \"" + workingDirectory.string() + "\" /grant Administrators:(F) /T";
                        response = executeCommand(cmd);
                    }
                }
                else if (action == "get_working_directory") {
                    response["working_directory"] = getWorkingDirectory();
                    response["success"] = true;
                }
                else if (action == "set_working_directory") {
                    if (!request.contains("path")) {
                        response["error"] = "Missing required field: path";
                        response["success"] = false;
                    }
                    else {
                        try {
                            setWorkingDirectory(request["path"]);
                            response["working_directory"] = getWorkingDirectory();
                            response["success"] = true;
                        }
                        catch (const std::exception& e) {
                            response["error"] = std::string("Failed to set working directory: ") + e.what();
                            response["success"] = false;
                        }
                    }
                }
                else {
                    response["error"] = "Unknown action: " + action;
                    response["success"] = false;
                }
            }
            catch (const json::exception& e) {
                response["error"] = std::string("JSON parse error: ") + e.what();
                response["success"] = false;
            }
            catch (const std::exception& e) {
                response["error"] = std::string("Error: ") + e.what();
                response["success"] = false;
            }

            return response.dump();
        }
    };
}