#pragma once
// 禁止C++17 codecvt头文件过时警告
#define _SILENCE_CXX17_CODECVT_HEADER_DEPRECATION_WARNING 1

#include <iostream>
#include <string>
#include <memory>
#include <array>
#include <cstdio>
#include <stdexcept>
#include <io.h>     
#include <fcntl.h> 
#include <string>

// 平台相关头文件
#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <fcntl.h>

#endif

#include <codecvt>
#include <vector>

namespace Colo {
    inline std::string RWwstring_to_utf8(const std::wstring& wstr) {
        if (wstr.empty()) return "";

        int size = WideCharToMultiByte(CP_UTF8, 0, wstr.c_str(), -1, nullptr, 0, nullptr, nullptr);
        std::string result(size - 1, 0);
        WideCharToMultiByte(CP_UTF8, 0, wstr.c_str(), -1, &result[0], size, nullptr, nullptr);
        return result;
    } //提取声明存在函数防止检查器报错

	// 将UTF-8字符串转换为宽字符串（wstring）
    inline std::wstring RWUTF8ToWString(const std::string& utf8Str)
    {
        if (utf8Str.empty())
            return std::wstring();

        // 获取所需的缓冲区大小
        int wideCharCount = MultiByteToWideChar(
            CP_UTF8,            // 源字符串编码为 UTF-8
            0,                  // 转换标志
            utf8Str.c_str(),    // 源字符串
            -1,                 // 自动确定字符串长度（包含 null 终止符）
            nullptr,            // 不接收输出，仅获取所需缓冲区大小
            0                   // 输出缓冲区大小为 0
        );

        if (wideCharCount == 0)
        {
            // 获取错误信息（可选）
            DWORD error = GetLastError();
            // 可以抛出异常或返回空字符串
            return std::wstring();
        }

        // 分配缓冲区
        std::vector<wchar_t> buffer(wideCharCount);

        // 执行实际转换
        int result = MultiByteToWideChar(
            CP_UTF8,
            0,
            utf8Str.c_str(),
            -1,
            buffer.data(),
            wideCharCount
        );

        if (result == 0)
        {
            DWORD error = GetLastError();
            return std::wstring();
        }

        // 构造并返回 wstring（去掉末尾的 null 终止符）
        return std::wstring(buffer.data(), buffer.size() - 1);
    }

}
//将utf8string转换为wstring


// 匿名管道类 - 用于执行外部命令并捕获其输出
class AnonymousPipe {
private:
#ifdef _WIN32
    // Windows平台：管道句柄和进程信息
    HANDLE hReadPipe;          // 读管道句柄
    HANDLE hWritePipe;         // 写管道句柄
    PROCESS_INFORMATION processInfo;  // 进程信息
#else
    // Unix/Linux平台：文件描述符和进程ID
    int pipefd[2];  // 管道文件描述符数组，pipefd[0]为读端，pipefd[1]为写端
    pid_t pid;      // 子进程ID
#endif

    bool success;           // 命令执行是否成功
    std::string command;    // 要执行的命令

public:
    // 构造函数
    explicit AnonymousPipe(const std::string& cmd) : command(cmd), success(false) {
        // 初始化平台特定的成员
#ifdef _WIN32
        hReadPipe = hWritePipe = nullptr;
        memset(&processInfo, 0, sizeof(processInfo));
#else
        pipefd[0] = pipefd[1] = -1;
        pid = -1;
#endif
        // 初始化管道并执行命令
        initializePipe();
    }

    // 析构函数
    ~AnonymousPipe() {
        cleanup();
    }

    // 删除拷贝构造函数和拷贝赋值运算符（禁止拷贝）
    AnonymousPipe(const AnonymousPipe&) = delete;
    AnonymousPipe& operator=(const AnonymousPipe&) = delete;

    // 移动构造函数
    AnonymousPipe(AnonymousPipe&& other) noexcept {
        moveFrom(other);
    }

    // 移动赋值运算符
    AnonymousPipe& operator=(AnonymousPipe&& other) noexcept {
        if (this != &other) {
            cleanup();
            moveFrom(other);
        }
        return *this;
    }

private:
    // 从另一个对象移动资源
    void moveFrom(AnonymousPipe& other) noexcept {
#ifdef _WIN32
        hReadPipe = other.hReadPipe;
        hWritePipe = other.hWritePipe;
        processInfo = other.processInfo;
        // 清空原对象
        other.hReadPipe = other.hWritePipe = nullptr;
        memset(&other.processInfo, 0, sizeof(other.processInfo));
#else
        pipefd[0] = other.pipefd[0];
        pipefd[1] = other.pipefd[1];
        pid = other.pid;
        // 清空原对象
        other.pipefd[0] = other.pipefd[1] = -1;
        other.pid = -1;
#endif
        success = other.success;
        command = std::move(other.command);
        other.success = false;
    }

    // 清理资源
    void cleanup() {
#ifdef _WIN32
        if (hReadPipe) {
            CloseHandle(hReadPipe);
            hReadPipe = nullptr;
        }
        if (hWritePipe) {
            CloseHandle(hWritePipe);
            hWritePipe = nullptr;
        }
        if (processInfo.hProcess) {
            CloseHandle(processInfo.hProcess);
        }
        if (processInfo.hThread) {
            CloseHandle(processInfo.hThread);
        }
#else
        if (pipefd[0] != -1) {
            close(pipefd[0]);
            pipefd[0] = -1;
        }
        if (pipefd[1] != -1) {
            close(pipefd[1]);
            pipefd[1] = -1;
        }
        // 等待子进程结束（避免僵尸进程）
        if (pid > 0) {
            waitpid(pid, nullptr, 0);
        }
#endif
    }

    // 初始化管道并执行命令
    bool initializePipe() {
#ifdef _WIN32
        // ============ Windows实现 ============
        // 设置安全属性，允许句柄被子进程继承
        SECURITY_ATTRIBUTES saAttr;
        saAttr.nLength = sizeof(SECURITY_ATTRIBUTES);
        saAttr.bInheritHandle = TRUE;
        saAttr.lpSecurityDescriptor = nullptr;

        // 创建匿名管道
        if (!CreatePipe(&hReadPipe, &hWritePipe, &saAttr, 0)) {
            std::cerr << "CreatePipe failed: " << GetLastError() << std::endl;
            return false;
        }

        // 确保读句柄不被子进程继承
        if (!SetHandleInformation(hReadPipe, HANDLE_FLAG_INHERIT, 0)) {
            std::cerr << "SetHandleInformation failed: " << GetLastError() << std::endl;
            return false;
        }

        // 准备启动信息
        STARTUPINFOA siStartInfo;
        memset(&siStartInfo, 0, sizeof(STARTUPINFOA));
        siStartInfo.cb = sizeof(STARTUPINFOA);
        // 将子进程的标准错误和标准输出重定向到管道写端
        siStartInfo.hStdError = hWritePipe;
        siStartInfo.hStdOutput = hWritePipe;
        // 子进程继承父进程的标准输入
        siStartInfo.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
        siStartInfo.dwFlags |= STARTF_USESTDHANDLES;

        // 准备命令行
        std::string cmdLine = command;

        // 创建子进程
        if (!CreateProcessA(
            nullptr,                    // 应用程序名（使用命令行）
            cmdLine.data(),             // 命令行
            nullptr,                    // 进程安全属性
            nullptr,                    // 线程安全属性
            TRUE,                       // 继承句柄
            0,                          // 创建标志
            nullptr,                    // 环境变量
            nullptr,                    // 当前目录
            &siStartInfo,               // 启动信息
            &processInfo                // 进程信息
        )) {
            std::cerr << "CreateProcess failed: " << GetLastError() << std::endl;
            return false;
        }

        // 关闭写句柄（父进程不需要）
        CloseHandle(hWritePipe);
        hWritePipe = nullptr;

#else
        // ============ Unix/Linux实现 ============
        // 创建管道
        if (pipe(pipefd) == -1) {
            std::cerr << "pipe() failed" << std::endl;
            return false;
        }

        // 创建子进程
        pid = fork();

        if (pid == -1) {
            // fork失败
            std::cerr << "fork() failed" << std::endl;
            close(pipefd[0]);
            close(pipefd[1]);
            return false;
        }

        if (pid == 0) {
            // ============ 子进程代码 ============
            close(pipefd[0]);  // 关闭读端

            // 将标准输出和标准错误重定向到管道写端
            dup2(pipefd[1], STDOUT_FILENO);
            dup2(pipefd[1], STDERR_FILENO);
            close(pipefd[1]);  // 关闭原始写端

            // 通过shell执行命令
            execl("/bin/sh", "sh", "-c", command.c_str(), nullptr);

            // 如果exec失败才会执行到这里
            std::cerr << "execl() failed" << std::endl;
            exit(EXIT_FAILURE);
        }
        else {
            // ============ 父进程代码 ============
            close(pipefd[1]);  // 关闭写端（父进程只读）
        }
#endif

        success = true;
        return true;
    }

public:
    // 检查命令是否成功启动
    bool isSuccessful() const {
        return success;
    }

    // 读取命令输出
    std::string readOutput() {
        if (!success) {
            return "";
        }

        std::string result;

#ifdef _WIN32
        // ============ Windows读取输出 ============
        constexpr size_t BUFFER_SIZE = 4096;
        CHAR buffer[BUFFER_SIZE];
        DWORD bytesRead;

        // 等待子进程结束
        WaitForSingleObject(processInfo.hProcess, INFINITE);

        // 从管道读取数据
        while (ReadFile(hReadPipe, buffer, BUFFER_SIZE - 1, &bytesRead, nullptr) && bytesRead > 0) {
            buffer[bytesRead] = '\0';
            result += buffer;
        }

        // 获取进程退出码
        DWORD exitCode;
        GetExitCodeProcess(processInfo.hProcess, &exitCode);

        // 关闭进程和线程句柄
        CloseHandle(processInfo.hProcess);
        CloseHandle(processInfo.hThread);
        memset(&processInfo, 0, sizeof(processInfo));

#else
        // ============ Unix/Linux读取输出 ============
        constexpr size_t BUFFER_SIZE = 4096;
        char buffer[BUFFER_SIZE];
        ssize_t bytesRead;

        // 等待子进程结束
        int status;
        waitpid(pid, &status, 0);

        // 从管道读取数据
        while ((bytesRead = read(pipefd[0], buffer, BUFFER_SIZE - 1)) > 0) {
            buffer[bytesRead] = '\0';
            result += buffer;
        }

        // 关闭读端
        close(pipefd[0]);
        pipefd[0] = -1;
#endif

        success = false;  // 标记为已读取完成
        return result;
    }

    // 静态方法：一次性执行命令并返回结果
    static std::pair<bool, std::string> execute(const std::string& command) {
        AnonymousPipe pipe(command);
        if (!pipe.isSuccessful()) {
            return { false, "" };
        }
        return { true, pipe.readOutput() };
    }

    // 获取执行的命令
    const std::string& getCommand() const {
        return command;
    }
};

inline void SetUTF8outLoceale() {
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
    std::setlocale(LC_ALL, ".UTF-8");
    system("chcp 65001");
}
