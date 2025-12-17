#pragma once
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winhttp.h>
#include "OtterCreatAlpha3.5/Otter.h"
#include "OtterCreatAlpha3.5/OtterWebView2Renderer.h"
#include "Agent.h"
#include "Prompt_Constant.h"
#include "tool.h"
#include <queue>
#include <mutex>
#include <thread>
#include <filesystem>
#include <shlobj.h> // For IFileDialog
#include "Database/DatabaseHandler.h"
#include "DownKnow.h"

//-- 初始化AI配置 --//
std::string API;
std::string APIKey;
std::string Model;
std::u8string SystemPrompt; // 系统提示语
float Temperature = 0.7f; // 温度
std::string UserCustomPrompt = ""; // 用户自定义提示词
std::string Live2DModelPath = "./model/shizuku/shizuku.model.json"; // Live2D 模型路径

//----链接库----//
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "shell32.lib")

//--配置--//


//----函数声明----//
// 初始化AI数据SQL数据库
bool _InitAIdataSql() {
    // 检查数据库文件是否存在
    const std::string _dbPath = "./datas/ai_meyu.db"; // 数据库文件路径

    // 修复1：使用filesystem正确检查文件是否存在
    if (std::filesystem::exists(_dbPath)) {
        return true; // 数据库文件存在，直接返回
    }

    // 没有数据库文件，创建新数据库
    // 1. 创建datas文件夹
    if (!std::filesystem::exists("./datas")) {
        if (!std::filesystem::create_directories("./datas")) {
            std::cerr << "创建datas目录失败" << std::endl;
            return false;
        }
    }

    // 2. 创建数据库文件并初始化
    O3S::DB::DatabaseHandler dbHandler("./datas/ai_meyu.db");
    if (!dbHandler.Open()) {
        std::cerr << "打开数据库失败" << std::endl;
        return false; // 打开数据库失败
    }

    // 创建表格
    std::string createTableSQL = R"(
        CREATE TABLE IF NOT EXISTS messages (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            role TEXT NOT NULL CHECK(role IN ('user', 'assistant', 'system', 'admin')),
            content TEXT NOT NULL,
            time TEXT NOT NULL,
            date TEXT NOT NULL,
            created_at DATETIME DEFAULT CURRENT_TIMESTAMP,
            updated_at DATETIME DEFAULT CURRENT_TIMESTAMP,
            CHECK(length(content) <= 10000),
            CHECK(date GLOB '????-??-??'),
            CHECK(time GLOB '??:??:??')
        );
        CREATE TABLE IF NOT EXISTS memory_pure (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            role TEXT NOT NULL,
            content TEXT NOT NULL,
            time TEXT NOT NULL,
            date TEXT NOT NULL,
            created_at DATETIME DEFAULT CURRENT_TIMESTAMP
        );
        CREATE TABLE IF NOT EXISTS memory_short (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            content TEXT NOT NULL,
            created_at DATETIME DEFAULT CURRENT_TIMESTAMP
        );
        CREATE TABLE IF NOT EXISTS memory_medium (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            content TEXT NOT NULL,
            created_at DATETIME DEFAULT CURRENT_TIMESTAMP
        );
        CREATE TABLE IF NOT EXISTS memory_long (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            content TEXT NOT NULL,
            created_at DATETIME DEFAULT CURRENT_TIMESTAMP
        );
    )";

    // 执行多条SQL语句需要分号分割，DatabaseHandler::Execute可能只支持单条
    // 这里我们分开执行
    std::vector<std::string> createTables = {
        R"(CREATE TABLE IF NOT EXISTS messages (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            role TEXT NOT NULL CHECK(role IN ('user', 'assistant', 'system', 'admin')),
            content TEXT NOT NULL,
            time TEXT NOT NULL,
            date TEXT NOT NULL,
            created_at DATETIME DEFAULT CURRENT_TIMESTAMP,
            updated_at DATETIME DEFAULT CURRENT_TIMESTAMP,
            CHECK(length(content) <= 10000),
            CHECK(date GLOB '????-??-??'),
            CHECK(time GLOB '??:??:??')
        ))",
        R"(CREATE TABLE IF NOT EXISTS memory_pure (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            role TEXT NOT NULL,
            content TEXT NOT NULL,
            time TEXT NOT NULL,
            date TEXT NOT NULL,
            created_at DATETIME DEFAULT CURRENT_TIMESTAMP
        ))",
        R"(CREATE TABLE IF NOT EXISTS memory_short (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            content TEXT NOT NULL,
            created_at DATETIME DEFAULT CURRENT_TIMESTAMP
        ))",
        R"(CREATE TABLE IF NOT EXISTS memory_medium (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            content TEXT NOT NULL,
            created_at DATETIME DEFAULT CURRENT_TIMESTAMP
        ))",
        R"(CREATE TABLE IF NOT EXISTS memory_long (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            content TEXT NOT NULL,
            created_at DATETIME DEFAULT CURRENT_TIMESTAMP
        ))"
    };

    for (const auto& sql : createTables) {
        if (!dbHandler.Execute(sql)) {
            std::cerr << "创建表失败: " << sql << std::endl;
            return false;
        }
    }

    // 创建索引
    std::vector<std::string> indexQueries = {
        "CREATE INDEX IF NOT EXISTS idx_role_date ON messages(role, date)",
        "CREATE INDEX IF NOT EXISTS idx_date ON messages(date)",
        "CREATE INDEX IF NOT EXISTS idx_role ON messages(role)",
        "CREATE INDEX IF NOT EXISTS idx_created_at ON messages(created_at)"
    };

    for (const auto& query : indexQueries) {
        if (!dbHandler.Execute(query)) {
            // 索引创建失败可以只警告，不一定需要返回false
            std::cerr << "警告：创建索引失败: " << query << std::endl;
            // 继续执行，不直接返回false
        }
    }

    std::cout << "数据库初始化成功: " << _dbPath << std::endl;
    return true; // 数据库创建成功
}

//string转u8输出(string)
std::string _u8(const std::string& str) {
    // 假设输入是本地编码（如GBK），需要转换为UTF-8
    int wsize = MultiByteToWideChar(CP_ACP, 0, str.c_str(), (int)str.size(), nullptr, 0);
    if (wsize == 0) return "";

    std::wstring wstr(wsize, 0);
    MultiByteToWideChar(CP_ACP, 0, str.c_str(), (int)str.size(), &wstr[0], wsize);

    int utf8size = WideCharToMultiByte(CP_UTF8, 0, wstr.c_str(), (int)wstr.size(),
        nullptr, 0, nullptr, nullptr);
    if (utf8size == 0) return "";

    std::string result(utf8size, 0);
    WideCharToMultiByte(CP_UTF8, 0, wstr.c_str(), (int)wstr.size(),
        &result[0], utf8size, nullptr, nullptr);
    return result;
}

//创建初始Json文件(string)(文件路径)
bool _CreateInitialJsonFile() {
	std::string path = "./config/api_config.json";
    // 检查文件是否存在
    if (std::filesystem::exists(path)) {
        return true; // 文件已存在，直接返回
	}
    //创建文件夹
    if (!std::filesystem::exists("./config")) {
        if (!std::filesystem::create_directories("./config")) {
            std::cerr << "创建./config目录失败" << std::endl;
            return false;
        }
    }
    //创建初始JSON内容
    json j;
    j["URL"] = "https://api.deepseek.com";
    j["KEY"] = "your_api_key_here";
    j["MODLE"] = "deepseek-chat";
    j["TEMPERATURE"] = 1.1;
    // 使用 _u8 确保中文字符串为 UTF-8 编码，防止 json 序列化失败
    j["USER_CUSTOM_PROMPT"] = _u8("你是一只可可爱爱的喵娘，你害怕被主人骂，你很细腻细致。你可以使用本地表情包来表达情感。表情包存放在 BQB 文件夹中。使用方式：在回复中直接包含 'BQB/文件名' (例如 'BQB/01.jpg')。可用表情包列表：BQB/01.jpg(生气), BQB/02.jpg(疑问), BQB/03.jpg(潮红坏笑), BQB/04.jpg(委屈哭), BQB/05.png(调戏坏笑), BQB/06.jpg(超级委屈的说), BQB/07.jpg(你是说我？), BQB/08.jpg(害羞焦虑), BQB/09.jpg(给你小花花), BQB/10.png(抱歉), BQB/11.png(尴尬幽怨)。请在适当的时候使用这些表情包让对话更生动。");
    j["LIVE2D_MODEL_PATH"] = "./model/shizuku/shizuku.model.json"; // Live2D 模型配置文件路径
    
    //将JSON内容写入文件
    std::ofstream file(path);
    if (!file.is_open()) {
        std::cout << "无法创建文件: " << path << std::endl;
        return false; // 文件创建失败
    }
    
    // 强制刷新缓冲区并关闭
    std::string jsonStr;
    try {
        // 尝试 dump，如果包含非 UTF-8 字符可能会抛出异常
        // 使用 error_handler_t::replace 忽略错误字符以防万一
        jsonStr = j.dump(4, ' ', false, json::error_handler_t::replace);
    } catch (const std::exception& e) {
        std::cout << "JSON Dump Error: " << e.what() << std::endl;
        // 如果 dump 失败，写入一个基本的 json 以免文件为空
        jsonStr = "{\n    \"error\": \"JSON serialization failed\"\n}";
    }

    if (jsonStr.empty()) {
        std::cout << "Error: JSON dump returned empty string!" << std::endl;
        jsonStr = "{}"; // 至少写入一个空对象
    }

    file.write(jsonStr.c_str(), jsonStr.size());
    return true; // 文件创建成功
}

//读取文件内容(string)(文件，需要赋值的六个值)
bool _ReadFileContent(std::string path,std::string &URL,std::string &KEY,std::string &MODLE, float &TEMP, std::string &CUSTOM_PROMPT, std::string &L2D_PATH) {
	std::ifstream file(path); // 打开文件
	//检查文件是否成功打开
    if (!file.is_open()) {
		std::cout << "No such file: " << path << std::endl;
        return false;
	}
	std::string line;// 用于存储每一行内容
	std::string AllText;// 用于存储整个文件内容
    while (std::getline(file, line)) {
		AllText += std::string(line.begin(), line.end()); // 将每一行转换为宽字符串并添加到AllText
    }
	
	try //防止解析错误崩溃
    {
        json j = json::parse(AllText); // 解析JSON内容
        // 检查基本字段
        if (j.contains("URL") && j.contains("KEY") && j.contains("MODLE")) {
            if (j.contains("URL") && j["URL"].is_string()) {
                URL = j["URL"].get<std::string>(); // 获取URL值
            }
            if (j.contains("KEY") && j["KEY"].is_string()) {
                KEY = j["KEY"].get<std::string>(); // 获取KEY值
            }
            if (j.contains("MODLE") && j["MODLE"].is_string()) {
                MODLE = j["MODLE"].get<std::string>(); // 获取MODLE值
            }
            
            // 读取新增参数，如果不存在则使用默认值并尝试回写（或者只是使用默认值）
            // 这里我们只读取，如果不存在就保持默认值
            if (j.contains("TEMPERATURE") && j["TEMPERATURE"].is_number()) {
                TEMP = j["TEMPERATURE"].get<float>();
            } else {
                 // 如果缺省，可以选择补全
                 std::cout << "Config missing TEMPERATURE, using default: " << TEMP << std::endl;
            }

            if (j.contains("USER_CUSTOM_PROMPT") && j["USER_CUSTOM_PROMPT"].is_string()) {
                 CUSTOM_PROMPT = j["USER_CUSTOM_PROMPT"].get<std::string>();
             } else {
                  std::cout << "Config missing USER_CUSTOM_PROMPT, using default." << std::endl;
             }

             if (j.contains("LIVE2D_MODEL_PATH") && j["LIVE2D_MODEL_PATH"].is_string()) {
                 L2D_PATH = j["LIVE2D_MODEL_PATH"].get<std::string>();
             } else {
                  // 如果缺失，不覆盖默认值，或者在这里打印日志
                  std::cout << "Config missing LIVE2D_MODEL_PATH, using default: " << L2D_PATH << std::endl;
             }

             // 检查完整性并回填缺失的键
             bool needUpdate = false;
             if (!j.contains("TEMPERATURE")) {
                 j["TEMPERATURE"] = TEMP;
                 needUpdate = true;
             }
             if (!j.contains("USER_CUSTOM_PROMPT")) {
                 j["USER_CUSTOM_PROMPT"] = CUSTOM_PROMPT;
                 needUpdate = true;
             }
             if (!j.contains("LIVE2D_MODEL_PATH")) {
                 j["LIVE2D_MODEL_PATH"] = L2D_PATH;
                 needUpdate = true;
             }
             
             if (needUpdate) {
                 std::ofstream outfile(path);
                 if (outfile.is_open()) {
                     outfile << j.dump(4);
                     outfile.close();
                     std::cout << "Config file updated with missing keys." << std::endl;
                 }
             }

             return true; // 成功读取并赋值
         }
         // 如果有字段缺失但文件解析成功，我们也认为成功，只是部分字段用了默认值
         // 但为了确保所有字段都被正确处理，最好是在上面就处理好
         // 当前逻辑已经处理了缺失字段的默认值和回写
         
        return true; 
    }
    catch (const std::exception& e)
    {
        std::cout << "JSON Parse Error: " << e.what() << std::endl;
        return false; // 解析错误
    }
    return false; // 解析失败
}

//全部初始化函数
bool _AllInit() {
    if (!_InitAIdataSql()) {
        std::cout << _u8("初始化失败") << std::endl;
        std::cout << _u8("数据库为sqlite3，因未知原因初始化失败，请检查数据库文件是否存在或是否有读写权限") << std::endl;
        return false;// 初始化失败，退出程序
    }

    // 数据库赋值
    O3S::DB::DatabaseHandler dbHandler("./datas/ai_meyu.db");
    if (!dbHandler.Open()) {
        std::cout << _u8("数据库打开失败，请检查数据库文件是否存在或是否有读写权限") << std::endl;
        return false;
    }
    std::cout << _u8("数据库初始化成功") << std::endl; // 初始化成功，继续执行程序

    //读取AI配置
    // -1.读取文件json
    if (!_CreateInitialJsonFile()) {// 创建初始json文件,如果不存在的话
        std::cout << _u8("创建初始配置文件失败，请检查程序目录是否有读写权限") << std::endl;
        return false;
    }
    if (!_ReadFileContent("./config/api_config.json", API, APIKey, Model, Temperature, UserCustomPrompt, Live2DModelPath)) {
        // 读取文件内容
        std::cout << _u8("读取AI配置文件失败，请检查文件是否存在或格式是否正确") << std::endl;
        return false;
    }
    return true; // 全部初始化成功
}

// 初始化环境
bool _InitEnvironment() {
    bool isPython = false;    // 初始化为false
    bool isNodejs = false;    // 初始化为false

    // 检查python环境 - 改进版本
    auto result1 = AnonymousPipe::execute("python --version");
    if (!result1.first) {
        auto result2 = AnonymousPipe::execute("py --version");
        if (!result2.first) {
            isPython = false;
        }
        else {
            isPython = true;
            std::cout << "Python found via 'py' command" << std::endl;
        }
    }
    else {
        isPython = true;
        std::cout << "Python found via 'python' command" << std::endl;
    }

    // 检查nodejs环境
    auto result3 = AnonymousPipe::execute("node --version");
    if (!result3.first) {
        isNodejs = false;
    }
    else {
        isNodejs = true;
        std::cout << "Node.js version: " << result3.second << std::endl;
    }

    // 环境检查提示
    if (!isPython) {
        int response = MessageBox(NULL,
            L"未检测到Python环境，是否自动部署环境？\n\n选择'是'：自动下载安装\n选择'否'：手动安装",
            L"环境检查",
            MB_YESNO | MB_ICONQUESTION);

        if (response == IDYES) {
            // 创建下载目录（使用用户目录避免权限问题）
            std::wstring downloadDir = L"C:\\Temp\\";
            std::wstring pythonExePath = downloadDir + L"python-3.12.4-amd64.exe";

            // 确保目录存在
            std::filesystem::create_directories(downloadDir);

            std::wcout << L"开始下载Python..." << std::endl;

            // 下载Python安装程序（添加更详细的日志）
            bool success = ConsoleFileDownloader::Download(
                L"https://www.python.org/ftp/python/3.12.4/python-3.12.4-amd64.exe",
                pythonExePath,
                true);

            if (success) {
                std::wcout << L"下载完成，准备安装..." << std::endl;

                // 使用ShellExecute以管理员权限运行安装程序
                SHELLEXECUTEINFOW sei = { sizeof(sei) };
                sei.lpVerb = L"runas";  // 请求管理员权限
                sei.lpFile = pythonExePath.c_str();
                sei.lpParameters = L"/quiet InstallAllUsers=1 PrependPath=1 Include_test=0";
                sei.nShow = SW_SHOWNORMAL;

                if (ShellExecuteExW(&sei)) {
                    MessageBox(NULL,
                        L"Python安装已启动，请等待安装完成。\n安装完成后请重新启动本程序。",
                        L"安装提示",
                        MB_OK | MB_ICONINFORMATION);

                    // 等待安装程序启动
                    Sleep(2000);

                    // 检查是否安装成功
                    auto checkResult = AnonymousPipe::execute("python --version");
                    if (!checkResult.first) {
                        MessageBox(NULL,
                            L"Python安装可能未完成或需要重启。\n请手动完成安装后重新启动本程序。",
                            L"安装检查",
                            MB_OK | MB_ICONWARNING);
                    }
                }
                else {
                    MessageBox(NULL,
                        L"无法启动Python安装程序，请尝试手动安装。",
                        L"安装错误",
                        MB_OK | MB_ICONERROR);
                }
            }
            else {
                MessageBox(NULL,
                    L"Python环境下载失败，可能原因：\n1. 网络连接问题\n2. 磁盘空间不足\n3. 权限问题\n\n请检查网络连接后重试。",
                    L"下载错误",
                    MB_OK | MB_ICONERROR);
            }
        }
    }

    if (!isNodejs) {
        int response = MessageBox(NULL,
            L"未检测到Node.js环境，是否自动部署环境？\n\n选择'是'：自动下载安装\n选择'否'：手动安装",
            L"环境检查",
            MB_YESNO | MB_ICONQUESTION);

        if (response == IDYES) {
            // 创建下载目录
            std::wstring downloadDir = L"C:\\Temp\\";
            std::wstring nodeMsiPath = downloadDir + L"node-v20.5.1-x64.msi";

            // 确保目录存在
            std::filesystem::create_directories(downloadDir);

            std::wcout << L"开始下载Node.js..." << std::endl;

            // 下载Node.js安装程序
            bool success = ConsoleFileDownloader::Download(
                L"https://nodejs.org/dist/v20.5.1/node-v20.5.1-x64.msi",
                nodeMsiPath,
                true);

            if (success) {
                std::wcout << L"下载完成，准备安装..." << std::endl;

                // 使用ShellExecute以管理员权限运行MSI安装程序
                std::wstring installCmd = L"msiexec /i \"" + nodeMsiPath + L"\" /quiet /norestart";

                SHELLEXECUTEINFOW sei = { sizeof(sei) };
                sei.lpVerb = L"runas";  // 请求管理员权限
                sei.lpFile = L"cmd.exe";
                sei.lpParameters = (L"/c " + installCmd).c_str();
                sei.nShow = SW_HIDE;  // 静默安装

                if (ShellExecuteExW(&sei)) {
                    MessageBox(NULL,
                        L"Node.js安装已启动，请等待安装完成。\n安装完成后请重新启动本程序。",
                        L"安装提示",
                        MB_OK | MB_ICONINFORMATION);

                    // 等待安装程序启动
                    Sleep(2000);

                    // 检查是否安装成功
                    auto checkResult = AnonymousPipe::execute("node --version");
                    if (!checkResult.first) {
                        MessageBox(NULL,
                            L"Node.js安装可能未完成或需要重启。\n请手动完成安装后重新启动本程序。",
                            L"安装检查",
                            MB_OK | MB_ICONWARNING);
                    }
                }
                else {
                    MessageBox(NULL,
                        L"无法启动Node.js安装程序，请尝试手动安装。",
                        L"安装错误",
                        MB_OK | MB_ICONERROR);
                }
            }
            else {
                MessageBox(NULL,
                    L"Node.js环境下载失败，可能原因：\n1. 网络连接问题\n2. 磁盘空间不足\n3. 权限问题\n\n请检查网络连接后重试。",
                    L"下载错误",
                    MB_OK | MB_ICONERROR);
            }
        }
    }

    // 最终环境检查
    if (isPython && isNodejs) {
        std::cout << "✅ 环境检查通过" << std::endl;
        return true;
    }
    else {
        std::string message = "环境检查未通过：\n";
        if (!isPython) message += "• Python环境缺失\n";
        if (!isNodejs) message += "• Node.js环境缺失\n";
        message += "\n请确保环境安装完成后重新启动本程序。";

        MessageBoxA(NULL, message.c_str(), "环境错误", MB_OK | MB_ICONERROR);
        return false;
    }
}

// 辅助函数：wstring 转 string (UTF-8)
std::string ConvertToUTF8(const std::wstring& wstr) {
    if (wstr.empty()) return std::string();
    int size_needed = WideCharToMultiByte(CP_UTF8, 0, &wstr[0], (int)wstr.size(), NULL, 0, NULL, NULL);
    std::string strTo(size_needed, 0);
    WideCharToMultiByte(CP_UTF8, 0, &wstr[0], (int)wstr.size(), &strTo[0], size_needed, NULL, NULL);
    return strTo;
}

