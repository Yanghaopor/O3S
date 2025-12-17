#pragma once
#include "ALL.h"
#include "_ai_node.h"
#include "Database/DatabaseHandler.h"
#include "Agent.h" // Added for AgentBuilder
#include <sstream>
#include <iomanip>
#include <ctime>
#include <numeric>
#include <thread>
#include <mutex>
#include <deque>
#include <vector>
#include <filesystem>
#include <nlohmann/json.hpp> // Ensure json is available
#include "PowerAgent.h"

using json = nlohmann::json;

// Ensure global config access
extern std::string API;
extern std::string APIKey;
extern std::string Model;
extern std::u8string SystemPrompt;
extern float Temperature;
extern std::string UserCustomPrompt;

namespace PowerAgent {

    class Agent {
    private:
        std::string _dbPath = "./datas/ai_meyu.db";
        AIcline::_ai_flow_node _aiNode;
        O3S::DB::DatabaseHandler _dbHandler;
        
        // Stack for events (User inputs and System task results)
        std::deque<std::string> _eventStack;
        std::mutex _stackMutex;

        // Logging for LOOKSON
        std::string _latestTaskLog;
        std::mutex _logMutex;

        // Get Current Date YYYY-MM-DD
        std::string GetCurrentDate() {
            auto now = std::chrono::system_clock::now();
            std::time_t now_c = std::chrono::system_clock::to_time_t(now);
            std::tm now_tm;
            localtime_s(&now_tm, &now_c);
            std::stringstream ss;
            ss << std::put_time(&now_tm, "%Y-%m-%d");
            return ss.str();
        }

        // Get Current Time HH:MM:SS
        std::string GetCurrentTime() {
            auto now = std::chrono::system_clock::now();
            std::time_t now_c = std::chrono::system_clock::to_time_t(now);
            std::tm now_tm;
            localtime_s(&now_tm, &now_c);
            std::stringstream ss;
            ss << std::put_time(&now_tm, "%H:%M:%S");
            return ss.str();
        }

        // Helper: Query single column
        std::vector<std::string> QueryColumn(const std::string& sql) {
            std::vector<std::string> results;
            // Use _dbHandler to query safely
            auto dbResults = _dbHandler.Query(sql);
            for (const auto& row : dbResults) {
                if (!row.empty()) {
                    // Assuming we want the first column if multiple exist, 
                    // but Query returns map, so order isn't guaranteed by map iterator.
                    // However, if we SELECT content ..., the key is "content".
                    // Let's just take the first value we find.
                    results.push_back(row.begin()->second);
                }
            }
            return results;
        }

        // Helper: Query all rows
        std::vector<std::string> QueryAllRows(const std::string& sql) {
            std::vector<std::string> results;
            auto dbResults = _dbHandler.Query(sql);
            for (const auto& row : dbResults) {
                std::stringstream ss;
                bool first = true;
                for (const auto& pair : row) {
                    if (!first) ss << " | ";
                    ss << pair.first << ": " << pair.second;
                    first = false;
                }
                results.push_back(ss.str());
            }
            return results;
        }

        void InsertPureMemory(const std::string& role, const std::string& content) {
            std::string safeContent = content;
            size_t pos = 0;
            while ((pos = safeContent.find("'", pos)) != std::string::npos) {
                safeContent.replace(pos, 1, "''");
                pos += 2;
            }
            std::string sql = "INSERT INTO memory_pure (role, content, time, date) VALUES ('" +
                role + "', '" + safeContent + "', '" + GetCurrentTime() + "', '" + GetCurrentDate() + "');";
            _dbHandler.Execute(sql);
        }

        void InsertMemory(const std::string& table, const std::string& content) {
            std::string safeContent = content;
            size_t pos = 0;
            while ((pos = safeContent.find("'", pos)) != std::string::npos) {
                safeContent.replace(pos, 1, "''");
                pos += 2;
            }
            std::string sql = "INSERT INTO " + table + " (content) VALUES ('" + safeContent + "');";
            _dbHandler.Execute(sql);
        }
        
        void ClearTable(const std::string& table) {
            _dbHandler.Execute("DELETE FROM " + table + ";");
            _dbHandler.Execute("DELETE FROM sqlite_sequence WHERE name='" + table + "';");
        }

        std::string GetTableContent(const std::string& table) {
            std::vector<std::string> rows = QueryColumn("SELECT content FROM " + table + " ORDER BY id ASC;");
            std::string all;
            for (const auto& r : rows) all += r + "\n";
            return all;
        }

        std::string Look() {
             std::stringstream ss;
             ss << "==== MEMORY DUMP ====\n\n";
             
             std::vector<std::string> tables = {"memory_pure", "memory_long", "memory_medium", "memory_short"};
             for(const auto& table : tables) {
                 ss << "--- Table: " << table << " ---\n";
                 std::string sql = "SELECT * FROM " + table + ";";
                 std::vector<std::string> rows = QueryAllRows(sql);
                 if(rows.empty()) {
                     ss << "(Empty)\n";
                 } else {
                     for(const auto& row : rows) {
                         ss << row << "\n";
                     }
                 }
                 ss << "\n";
             }
             ss << "====================\n";
             return ss.str();
        }

        std::string LookSon() {
             std::lock_guard<std::mutex> lock(_logMutex);
             if (_latestTaskLog.empty()) {
                 return "No task logs available.";
             }
             return "==== LATEST TASK LOG ====\n" + _latestTaskLog + "\n=========================";
        }

    private:
        std::atomic<bool> _enableFastResponse{ true }; // Default to true: Prefer Fast Response for single tasks

    public:
        // Toggle Fast Response Mode
        // If true: Single tasks reporting completion (isEnd=true) will NOT trigger a summary.
        // If false: Summary is ALWAYS triggered at the end, even if fast response occurred.
        void SetFastResponseMode(bool enable) {
            _enableFastResponse = enable;
        }

        bool GetFastResponseMode() const {
            return _enableFastResponse;
        }

        // Helper: Add event to stack with size limit
        void AddEvent(const std::string& event) {
            std::lock_guard<std::mutex> lock(_stackMutex);
            if (_eventStack.size() >= 20) { // Limit stack size to 20
                _eventStack.pop_front();
            }
            _eventStack.push_back(event);
        }

    private:

    private:
        // Task Execution Thread Function
        void TaskWorker(std::vector<std::string> tasks, std::string api, std::string key, std::string model, Agent* agent) {
            std::string taskDir = "./Task";
            if (!std::filesystem::exists(taskDir)) {
                std::filesystem::create_directory(taskDir);
            }

            std::stringstream summary;
            summary << "Task Execution Report:\n";

            // Local log collector
            auto logStream = std::make_shared<std::stringstream>();
            auto hasFastResponse = std::make_shared<bool>(false);
            *logStream << "Task Worker Started at " << agent->GetCurrentTime() << "\n";

            for (size_t i = 0; i < tasks.size(); ++i) {
                summary << "Task " << (i + 1) << ": " << tasks[i] << "\n";
                *logStream << "--- Task " << (i + 1) << ": " << tasks[i] << " ---\n";
                
                // Create AgentBuilder for each task (or reuse? Create new for clean state)
                // Use default params for now: TopP=1, MaxTokens=4000, Temp=Temperature
                AgentBuilder builder(api, key, model, 1, 4000, Temperature, taskDir);
                
                // Set logging callback
                builder.set_progress_callback([logStream, agent, hasFastResponse](std::string type, std::string content) {
                     std::lock_guard<std::mutex> lock(agent->_logMutex);
                    *logStream << "[" << agent->GetCurrentTime() << "] [" << type << "] " << content << "\n";
                     
                     // Limit temporary log size
                     std::string currentLog = logStream->str();
                     if (currentLog.size() > 5000) {
                         currentLog = currentLog.substr(currentLog.size() - 5000);
                     }
                     agent->_latestTaskLog = currentLog; // 实时更新

                     // Fast Response Logic
                     // Only trigger if Fast Response is Enabled in Agent
                     if (agent->GetFastResponseMode()) {
                         // Check for isEnd=true in AI Response
                         if (type == "log" && content.find("AI Response: ") == 0) {
                             try {
                                 std::string jsonStr = content.substr(13); // Skip "AI Response: "
                                 size_t jsonStart = jsonStr.find("{");
                                 size_t jsonEnd = jsonStr.rfind("}");
                                 if (jsonStart != std::string::npos && jsonEnd != std::string::npos) {
                                     jsonStr = jsonStr.substr(jsonStart, jsonEnd - jsonStart + 1);
                                     auto j = json::parse(jsonStr);
                                     if (j.contains("isEnd") && j["isEnd"].get<bool>() == true) {
                                         // Check if we already sent a fast response to avoid duplicates
                                         if (*hasFastResponse) return; 

                                         std::string msg;
                                         if (j.contains("Msg") && j["Msg"].is_string()) {
                                             msg = j["Msg"].get<std::string>();
                                         } else if (j.contains("output") && j["output"].is_string()) {
                                             msg = j["output"].get<std::string>();
                                         }
                                         
                                         if (!msg.empty()) {
                                             agent->AddEvent("[SYSTEM]: " + msg);
                                             *hasFastResponse = true;
                                         }
                                     }
                                 }
                             } catch (...) {}
                         }
                     }
                });

                bool success = builder._setTask(tasks[i]);
                std::string result = builder.get_final_output();
                
                summary << "Status: " << (success ? "Completed" : "Failed") << "\n";
                summary << "Result: " << result << "\n\n";
                
                *logStream << "Task Finished. Status: " << (success ? "Completed" : "Failed") << "\n";
                *logStream << "Result: " << result << "\n\n";
                
                 // 任务完成后也更新一次日志
                {
                    std::lock_guard<std::mutex> lock(agent->_logMutex);
                    std::string currentLog = logStream->str();
                    if (currentLog.size() > 5000) {
                        currentLog = currentLog.substr(currentLog.size() - 5000);
                    }
                    agent->_latestTaskLog = currentLog;
                }
            }
            
            *logStream << "Task Worker Finished at " << agent->GetCurrentTime() << "\n";

            // Update Agent's latest log
            {
                std::lock_guard<std::mutex> lock(agent->_logMutex);
                std::string currentLog = logStream->str();
                if (currentLog.size() > 5000) {
                    currentLog = currentLog.substr(currentLog.size() - 5000);
                }
                agent->_latestTaskLog = currentLog;
            }

            // Push result to Main Agent's stack using helper
            // Logic:
            // 1. If Fast Response is DISABLED: ALWAYS push summary.
            // 2. If Fast Response is ENABLED:
            //    - If hasFastResponse is true: DO NOT push summary (avoid duplicate).
            //    - If hasFastResponse is false (e.g. multi-task or no isEnd detected): PUSH summary.
            //    - EXCEPT if multiple tasks? User logic seems to imply "Single task end fast response OR Multi task summary".
            //    - Let's stick to: If FastResponse happened, suppress summary. If not, show summary.
            
            if (!agent->GetFastResponseMode() || !*hasFastResponse) {
                agent->AddEvent("[SYSTEM]: " + summary.str());
            }
        }

    public:
        Agent() : _dbHandler(_dbPath), _aiNode(API, APIKey, Model, 1, 4000, Temperature) {
            _dbHandler.Open();
            // JSON Output Prompt
            std::string basePrompt = "You are a helpful AI assistant.\n"
                               "IMPORTANT: You HAVE the ability to access the internet, read/write files, and perform system operations by delegating tasks to sub-agents.\n"
                               "Environment: Windows 10/11.\n"
                               "For system operations (e.g., getting hardware info, file operations), ALWAYS prefer using native PowerShell or CMD commands directly over creating and running Python scripts, unless explicitly requested or if the task requires complex logic best handled by Python.\n"
                               "When using PowerShell/CMD to retrieve system info, specify the exact properties needed to avoid performance lag (e.g., use 'wmic cpu get name' instead of dumping all system info).\n"
                               "If the user asks for real-time information (like time, news, weather) or something you don't know, you MUST create a Task to search for it.\n"
                               "NEVER say 'I don't have access to real-time information' without trying to search for it first.\n"
                               "\n"
                               "RESPONSE FORMAT (JSON ONLY):\n"
                               "You MUST respond in JSON format with two keys:\n"
                               "1. 'output': The string response to be shown to the user.\n"
                               "2. 'Task': A list of strings, where each string is a task description for the Agent to execute.\n"
                               "Example: {\"output\": \"I will check the weather for you.\", \"Task\": [\"Search for current weather in Tokyo\", \"Get current time\"]}\n"
                               "If no tasks are needed, 'Task' should be an empty list [].\n"
                               "Tasks will be executed in the './Task' folder by a worker agent.\n"
                               "You can execute multiple tasks simultaneously (sequentially in background).\n"
                               "While tasks are running, you can continue to chat.\n"
                               "When tasks finish, you will receive a [SYSTEM] message with the summary.";
            
            // Append User Custom Prompt if exists
            if (!UserCustomPrompt.empty()) {
                basePrompt += "\n\n[USER CUSTOM PROMPT]:\n" + UserCustomPrompt;
            }
            
            _aiNode.set_prompt(basePrompt);
            _aiNode.set_Object_Memory(false);
        }

        ~Agent() {
            _dbHandler.Close();
        }

        bool HasPendingEvents() {
            std::lock_guard<std::mutex> lock(_stackMutex);
            return !_eventStack.empty();
        }

        std::string Chat(std::string userInput) {
            std::string commandOutput = "";
            bool isCommand = false;

            if (userInput == "LOOK") {
                commandOutput = Look();
                isCommand = true;
            }
            else if (userInput == "LOOKSON") {
                commandOutput = LookSon();
                isCommand = true;
            }
            else if (userInput == "CONTEXT") {
                std::string ctx = BuildContext();
                commandOutput = "==== CURRENT CONTEXT ====\n" + ctx + "\n=========================";
                isCommand = true;
            }
            else if (userInput == "CLEAR") {
                ClearTable("memory_short");
                ClearTable("memory_medium");
                ClearTable("memory_long");
                ClearTable("memory_pure");
                commandOutput = "All memory cleared.";
                isCommand = true;
            }

            // 0. Convert input to UTF-8
            std::string userInputUtf8 = _u8(userInput);

            // 1. Push User Input to Stack (Only if NOT a command and NOT empty)
            if (!isCommand && !userInput.empty()) {
                AddEvent("[USER]: " + userInputUtf8);
            }

            std::string finalResponse = "";

            // 2. Process Stack (One by One logic)
            // We drain the stack of SYSTEM messages first to update context,
            // then process the USER message.
            std::deque<std::string> currentEvents;
            {
                std::lock_guard<std::mutex> lock(_stackMutex);
                currentEvents = _eventStack;
                _eventStack.clear();
            }

            for (const auto& event : currentEvents) {
                // Determine role
                std::string role = "[UNKNOWN]";
                std::string content = event;
                if (event.find("[USER]:") == 0) {
                    role = "[USER]";
                    content = event.substr(8); // Remove prefix
                } else if (event.find("[SYSTEM]:") == 0) {
                    role = "[SYSTEM]";
                    content = event.substr(9);
                }

                // Insert to Pure Memory
                InsertPureMemory(role, content);
                
                // Insert to Short Memory
                InsertMemory("memory_short", event); // Keep prefix for short memory context

                // Manage Memory (Compress/Refine)
                ManageMemory();

                // If it's a SYSTEM message, we don't necessarily need to reply immediately, 
                // just update memory.
                // If it's a USER message, we MUST reply.
                if (role == "[USER]" || role == "[SYSTEM]") {
                    std::string context = BuildContext();
                    std::string response = _aiNode.send_message_and_receives(context);

                    // Parse JSON Response
                    std::string outputText;
                    std::vector<std::string> tasks;
                    
                    // 标记是否为纯JSON响应（可能包含Task）
                    bool isJson = false;

                    try {
                        // Find JSON object start/end to handle potential noise
                        size_t jsonStart = response.find("{");
                        size_t jsonEnd = response.rfind("}");
                        if (jsonStart != std::string::npos && jsonEnd != std::string::npos) {
                            std::string jsonStr = response.substr(jsonStart, jsonEnd - jsonStart + 1);
                            json j = json::parse(jsonStr);
                            
                            isJson = true;

                            if (j.contains("output")) {
                                outputText = j["output"].get<std::string>();
                            }
                            // 如果output为空，但有Task，则可能是一个纯Task指令
                            // 这种情况下，我们不需要记录空回复，也不需要让AI说空话
                            
                            if (j.contains("Task") && j["Task"].is_array()) {
                                for (auto& t : j["Task"]) {
                                    tasks.push_back(t.get<std::string>());
                                }
                            }
                        } else {
                            // Fallback if not JSON
                            outputText = response;
                        }
                    } catch (...) {
                        outputText = response; // Fallback
                    }

                    // Handle Tasks
                    if (!tasks.empty()) {
                         // 定义变量以在lambda中捕获
                         std::string api = API;
                         std::string key = APIKey;
                         std::string model = Model;
                        // Launch Thread
                        std::thread t([tasks, api, key, model, this]() {
                            TaskWorker(tasks, api, key, model, this);
                        });
                        t.detach();
                    }

                    // Record AI Response
                    // Only record response if it's not empty or if it's a reply to USER
                    // If it's a reaction to SYSTEM and output is just acknowledgement, we might want to suppress?
                    // But user wants "AI one by one output", so we should output it.
                    if (!outputText.empty()) {
                        InsertPureMemory("[MYSELF]", outputText);
                        InsertMemory("memory_short", "[MYSELF]: " + outputText);
                        ManageMemory();
                        finalResponse = outputText;
                    }
                }
            }

            // Combine command output and AI response
            if (!commandOutput.empty()) {
                if (!finalResponse.empty()) {
                    return commandOutput + "\n\n" + finalResponse;
                }
                return commandOutput;
            }

            return finalResponse;
        }

    private:
        void ManageMemory() {
            // ---- Short -> Medium ----
            std::string shortMem = GetTableContent("memory_short");
            if (shortMem.length() > 5000) {
                std::cout << "[Memory] Compressing Short to Medium..." << std::endl;
                std::string summary = Summarize(shortMem, 100); 
                InsertMemory("memory_medium", summary);
                ClearTable("memory_short");
            }

            // ---- Medium -> Long ----
            std::string mediumMem = GetTableContent("memory_medium");
            if (mediumMem.length() > 5000) { 
                std::cout << "[Memory] Compressing Medium to Long..." << std::endl;
                std::string summary = Summarize(mediumMem, 500); 
                InsertMemory("memory_long", summary);
                ClearTable("memory_medium");
            }

            // ---- Long Purification ----
            std::string longMem = GetTableContent("memory_long");
            if (longMem.length() > 1000) {
                std::cout << "[Memory] Refining Long Memory..." << std::endl;
                std::string refined = Refine(longMem);
                ClearTable("memory_long");
                InsertMemory("memory_long", refined);
            }
        }

        std::string Summarize(const std::string& content, int maxWords) {
            std::string prompt = _u8("请将以下对话内容总结为") + std::to_string(maxWords) + _u8("字以内的摘要，保留关键信息：\n") + content;
            return _aiNode.send_message_and_receives(prompt);
        }

        std::string Refine(const std::string& content) {
            std::string prompt = _u8("请对以下长期记忆进行自我提纯，合并重复信息，去除无关细节，保留核心知识和用户偏好，控制在1000字以内：\n") + content;
            return _aiNode.send_message_and_receives(prompt);
        }

        std::string BuildContext() {
            std::stringstream ss;
            
            // Inject Current Time
            ss << "Current Date/Time: " << GetCurrentDate() << " " << GetCurrentTime() << "\n";

            std::string sysPrompt(SystemPrompt.begin(), SystemPrompt.end());
            ss << "System: " << sysPrompt << "\n\n";

            std::string longMem = GetTableContent("memory_long");
            if (!longMem.empty()) {
                ss << _u8("长期记忆:\n") << longMem << "\n\n";
            }

            std::string mediumMem = GetTableContent("memory_medium");
            if (!mediumMem.empty()) {
                ss << _u8("中期记忆:\n") << mediumMem << "\n\n";
            }

            std::string shortMem = GetTableContent("memory_short");
            if (!shortMem.empty()) {
                ss << _u8("短期记忆 (当前对话):\n") << shortMem << "\n";
            }

            return ss.str();
        }
    };
}
