// FileDownloader.h
#pragma once

#ifndef FILE_DOWNLOADER_H
#define FILE_DOWNLOADER_H

#include <windows.h>
#include <urlmon.h>
#include <atlbase.h>
#include <functional>
#include <string>
#include <thread>
#include <atomic>
#include <mutex>
#include <condition_variable>
#include <filesystem>
#include <sstream>
#include <iostream>
#pragma comment(lib, "urlmon.lib")

class FileDownloader
{
private:
    // 自定义IBindStatusCallback实现
    class DownloadCallback : public IBindStatusCallback
    {
    private:
        FileDownloader* m_pOwner;
        ULONG m_refCount;
        std::function<void(ULONG, ULONG, ULONG)> m_progressCallback;
        std::atomic<bool> m_cancelled;
        DWORD m_lastProgressTime;

        // 避免使用_InterlockedIncrement/_InterlockedDecrement，使用标准原子操作
        ULONG AddRefImpl() { return ++m_refCount; }
        ULONG ReleaseImpl()
        {
            ULONG newCount = --m_refCount;
            if (newCount == 0)
            {
                delete this;
            }
            return newCount;
        }

    public:
        DownloadCallback(FileDownloader* pOwner,
            std::function<void(ULONG, ULONG, ULONG)> progressCallback)
            : m_pOwner(pOwner)
            , m_refCount(1)
            , m_progressCallback(progressCallback)
            , m_cancelled(false)
            , m_lastProgressTime(0)
        {
        }

        // IUnknown接口
        STDMETHOD(QueryInterface)(REFIID riid, void** ppvObject) override
        {
            if (riid == IID_IUnknown || riid == IID_IBindStatusCallback)
            {
                *ppvObject = static_cast<IBindStatusCallback*>(this);
                AddRefImpl();
                return S_OK;
            }
            *ppvObject = nullptr;
            return E_NOINTERFACE;
        }

        STDMETHOD_(ULONG, AddRef)() override
        {
            return AddRefImpl();
        }

        STDMETHOD_(ULONG, Release)() override
        {
            return ReleaseImpl();
        }

        // IBindStatusCallback接口
        STDMETHOD(OnStartBinding)(DWORD /*dwReserved*/, IBinding* /*pib*/) override
        {
            return S_OK;
        }

        STDMETHOD(GetPriority)(LONG* /*pnPriority*/) override
        {
            return E_NOTIMPL;
        }

        STDMETHOD(OnLowResource)(DWORD /*reserved*/) override
        {
            return S_OK;
        }

        STDMETHOD(OnProgress)(ULONG ulProgress, ULONG ulProgressMax,
            ULONG ulStatusCode, LPCWSTR /*szStatusText*/) override
        {
            // 检查是否取消
            if (m_cancelled.load())
            {
                return E_ABORT;
            }

            // 限制进度更新频率（每100ms更新一次）
            DWORD currentTime = GetTickCount();
            if (currentTime - m_lastProgressTime > 100 || ulProgress == ulProgressMax)
            {
                if (m_progressCallback)
                {
                    m_progressCallback(ulProgress, ulProgressMax, ulStatusCode);
                }
                m_lastProgressTime = currentTime;
            }

            return S_OK;
        }

        STDMETHOD(OnStopBinding)(HRESULT /*hresult*/, LPCWSTR /*szError*/) override
        {
            return S_OK;
        }

        STDMETHOD(GetBindInfo)(DWORD* /*grfBINDF*/, BINDINFO* /*pbindinfo*/) override
        {
            return S_OK;
        }

        STDMETHOD(OnDataAvailable)(DWORD /*grfBSCF*/, DWORD /*dwSize*/,
            FORMATETC* /*pformatetc*/, STGMEDIUM* /*pstgmed*/) override
        {
            return S_OK;
        }

        STDMETHOD(OnObjectAvailable)(REFIID /*riid*/, IUnknown* /*punk*/) override
        {
            return S_OK;
        }

        void Cancel()
        {
            m_cancelled.store(true);
        }

        bool IsCancelled() const
        {
            return m_cancelled.load();
        }
    };

private:
    std::thread m_downloadThread;
    std::atomic<bool> m_isDownloading;
    std::atomic<bool> m_cancelled;
    std::mutex m_mutex;
    std::condition_variable m_cv;
    HRESULT m_lastResult;

public:
    FileDownloader()
        : m_isDownloading(false)
        , m_cancelled(false)
        , m_lastResult(S_OK)
    {
    }

    ~FileDownloader()
    {
        CancelDownload();
        WaitForCompletion();
    }

    // 阻塞式下载
    bool DownloadFile(const std::wstring& url, const std::wstring& localPath,
        std::function<void(ULONG, ULONG, ULONG)> progressCallback = nullptr,
        DWORD flags = 0)
    {
        // 如果正在下载，先等待完成
        if (m_isDownloading.load())
        {
            WaitForCompletion();
        }

        m_isDownloading.store(true);
        m_cancelled.store(false);

        // 创建回调对象
        DownloadCallback* pCallback = new DownloadCallback(this, progressCallback);
        CComPtr<IBindStatusCallback> spCallback(pCallback);

        // 设置绑定标志
        if (flags == 0)
        {
            flags = BINDF_GETNEWESTVERSION | BINDF_PRAGMA_NO_CACHE;
        }

        // 执行下载
        m_lastResult = URLDownloadToFile(nullptr, url.c_str(), localPath.c_str(),
            flags, spCallback);

        m_isDownloading.store(false);

        return SUCCEEDED(m_lastResult);
    }

    // 异步下载（在新线程中执行）
    bool DownloadFileAsync(const std::wstring& url, const std::wstring& localPath,
        std::function<void(ULONG, ULONG, ULONG)> progressCallback = nullptr,
        std::function<void(bool, HRESULT)> completionCallback = nullptr,
        DWORD flags = 0)
    {
        // 如果正在下载，返回false
        if (m_isDownloading.load())
        {
            return false;
        }

        m_isDownloading.store(true);
        m_cancelled.store(false);

        // 启动下载线程
        m_downloadThread = std::thread([this, url, localPath, progressCallback, completionCallback, flags]()
            {
                bool success = false;
                HRESULT hr = S_OK;

                try
                {
                    DownloadCallback* pCallback = new DownloadCallback(this, progressCallback);
                    CComPtr<IBindStatusCallback> spCallback(pCallback);

                    DWORD downloadFlags = flags;
                    if (downloadFlags == 0)
                    {
                        downloadFlags = BINDF_GETNEWESTVERSION | BINDF_PRAGMA_NO_CACHE;
                    }

                    hr = URLDownloadToFile(nullptr, url.c_str(), localPath.c_str(),
                        downloadFlags, spCallback);

                    success = SUCCEEDED(hr);
                    m_lastResult = hr;
                }
                catch (...)
                {
                    hr = E_FAIL;
                    m_lastResult = hr;
                    success = false;
                }

                m_isDownloading.store(false);

                // 调用完成回调
                if (completionCallback)
                {
                    completionCallback(success, hr);
                }
            });

        return true;
    }

    // 取消下载
    void CancelDownload()
    {
        m_cancelled.store(true);
    }

    // 等待下载完成
    void WaitForCompletion()
    {
        if (m_downloadThread.joinable())
        {
            m_downloadThread.join();
        }
    }

    // 检查是否正在下载
    bool IsDownloading() const
    {
        return m_isDownloading.load();
    }

    // 获取最后的结果
    HRESULT GetLastResult() const
    {
        return m_lastResult;
    }

    // 静态帮助方法：直接下载文件
    static bool Download(const std::wstring& url, const std::wstring& localPath,
        std::function<void(ULONG, ULONG, ULONG)> progressCallback = nullptr)
    {
        FileDownloader downloader;
        return downloader.DownloadFile(url, localPath, progressCallback);
    }
};

// 继承 FileDownloader 的阻塞下载类
class ConsoleFileDownloader : public FileDownloader
{
private:
    // 进度条显示相关变量
    int m_lastPercentage;
    std::chrono::steady_clock::time_point m_lastUpdateTime;
    ULONG m_lastDownloadedBytes;

    // 计算下载速度
    double CalculateSpeed(ULONG currentBytes)
    {
        auto now = std::chrono::steady_clock::now();
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            now - m_lastUpdateTime).count();

        if (elapsed == 0) return 0;

        double speed = (currentBytes - m_lastDownloadedBytes) * 1000.0 / elapsed; // 字节/秒
        m_lastDownloadedBytes = currentBytes;
        m_lastUpdateTime = now;

        return speed;
    }

    // 格式化速度显示
    std::wstring FormatSpeed(double bytesPerSec)
    {
        std::wstringstream ss;

        if (bytesPerSec >= 1024 * 1024) // MB/s
        {
            ss << std::fixed << std::setprecision(1)
                << bytesPerSec / (1024 * 1024) << L" MB/s";
        }
        else if (bytesPerSec >= 1024) // KB/s
        {
            ss << std::fixed << std::setprecision(1)
                << bytesPerSec / 1024 << L" KB/s";
        }
        else // B/s
        {
            ss << static_cast<int>(bytesPerSec) << L" B/s";
        }

        return ss.str();
    }

    // 进度显示回调函数
    void ProgressCallback(ULONG progress, ULONG total, ULONG statusCode)
    {
        if (statusCode == BINDSTATUS_DOWNLOADINGDATA && total > 0)
        {
            int percentage = static_cast<int>((static_cast<double>(progress) / total) * 100);

            // 限制更新频率，避免闪烁
            if (percentage != m_lastPercentage || progress == total)
            {
                double speed = CalculateSpeed(progress);
                std::wstring speedStr = FormatSpeed(speed);

                // 绘制进度条
                const int barWidth = 50;
                int pos = (barWidth * percentage) / 100;

                std::wcout << L"\r[";
                for (int i = 0; i < barWidth; ++i)
                {
                    if (i < pos) std::wcout << L"=";
                    else if (i == pos) std::wcout << L">";
                    else std::wcout << L" ";
                }
                std::wcout << L"] ";
                std::wcout << std::setw(3) << percentage << L"% ";
                std::wcout << L"(" << progress / 1024 << L"KB/" << total / 1024 << L"KB) ";
                std::wcout << speedStr;
                std::wcout.flush();

                m_lastPercentage = percentage;
            }
        }
        else if (statusCode == BINDSTATUS_CONNECTING)
        {
            std::wcout << L"\r连接服务器中..." << std::wstring(70, ' ');
            std::wcout.flush();
        }
        else if (statusCode == BINDSTATUS_FINDINGRESOURCE)
        {
            std::wcout << L"\r查找资源中..." << std::wstring(70, ' ');
            std::wcout.flush();
        }
        else if (statusCode == BINDSTATUS_ENDDOWNLOADDATA)
        {
            std::wcout << L"\r✅ 下载完成!" << std::wstring(70, ' ') << std::endl;
        }
    }

public:
    ConsoleFileDownloader()
        : m_lastPercentage(-1)
        , m_lastUpdateTime(std::chrono::steady_clock::now())
        , m_lastDownloadedBytes(0)
    {
    }

    // 阻塞下载函数（显示进度）
    bool DownloadWithProgress(const std::wstring& url, const std::wstring& filePath, bool showProgress = true)
    {
        // 初始化进度变量
        m_lastPercentage = -1;
        m_lastUpdateTime = std::chrono::steady_clock::now();
        m_lastDownloadedBytes = 0;

        // 检查路径是否存在
        std::filesystem::path path(filePath);
        std::filesystem::path dir = path.parent_path();

        if (!dir.empty() && !std::filesystem::exists(dir))
        {
            std::wcout << L"创建目录: " << dir.wstring() << std::endl;
            std::filesystem::create_directories(dir);
        }

        // 显示开始信息
        std::wstring fileName = path.filename().wstring();
        std::wcout << L"开始下载: " << fileName << std::endl;
        std::wcout << L"URL: " << url << std::endl;
        std::wcout << L"保存到: " << filePath << std::endl;

        // 执行下载
        bool result;
        if (showProgress)
        {
            result = this->DownloadFile(url, filePath,
                std::bind(&ConsoleFileDownloader::ProgressCallback, this,
                    std::placeholders::_1,
                    std::placeholders::_2,
                    std::placeholders::_3));
        }
        else
        {
            result = this->DownloadFile(url, filePath, nullptr);
        }

        // 显示结果
        if (result)
        {
            // 获取文件大小
            try
            {
                if (std::filesystem::exists(filePath))
                {
                    auto fileSize = std::filesystem::file_size(filePath);
                    std::wcout << L"✅ 下载成功! 文件大小: "
                        << fileSize << L" 字节 ("
                        << fileSize / 1024 << L" KB)" << std::endl;
                }
                else
                {
                    std::wcout << L"⚠ 下载完成但文件未找到!" << std::endl;
                }
            }
            catch (...)
            {
                std::wcout << L"✅ 下载成功!" << std::endl;
            }
        }
        else
        {
            HRESULT hr = this->GetLastResult();
            std::wcout << L"❌ 下载失败! 错误码: 0x" << std::hex << hr << std::dec << std::endl;

            // 显示常见错误信息
            switch (hr)
            {
            case INET_E_DOWNLOAD_FAILURE:
                std::wcout << L"网络下载失败，请检查网络连接和URL" << std::endl;
                break;
            case E_ACCESSDENIED:
                std::wcout << L"访问被拒绝，请检查文件路径权限" << std::endl;
                break;
            case E_OUTOFMEMORY:
                std::wcout << L"内存不足" << std::endl;
                break;
            case HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND):
                std::wcout << L"保存路径无效或无法创建文件" << std::endl;
                break;
            case HRESULT_FROM_WIN32(ERROR_PATH_NOT_FOUND):
                std::wcout << L"保存路径不存在或无法访问" << std::endl;
                break;
            default:
                std::wcout << L"未知错误，请检查网络和URL" << std::endl;
            }
        }

        return result;
    }

    // 简化的阻塞下载函数（带进度显示）
    static bool Download(const std::wstring& url, const std::wstring& filePath, bool showProgress = true)
    {
        ConsoleFileDownloader downloader;
        return downloader.DownloadWithProgress(url, filePath, showProgress);
    }

    // 批量下载函数（逐个下载）
    bool DownloadBatch(const std::vector<std::pair<std::wstring, std::wstring>>& downloads,
        bool showProgress = true)
    {
        int total = static_cast<int>(downloads.size());
        int successCount = 0;
        int failCount = 0;

        std::wcout << L"开始批量下载 (" << total << L" 个文件)" << std::endl;

        for (int i = 0; i < total; ++i)
        {
            const auto& download = downloads[i];
            std::wstring url = download.first;
            std::wstring filePath = download.second;

            std::wcout << L"\n════════════════════════════════════════" << std::endl;
            std::wcout << L"下载文件 " << (i + 1) << L"/" << total << L": "
                << std::filesystem::path(filePath).filename().wstring() << std::endl;

            if (DownloadWithProgress(url, filePath, showProgress))
            {
                successCount++;
            }
            else
            {
                failCount++;
            }
        }

        std::wcout << L"\n════════════════════════════════════════" << std::endl;
        std::wcout << L"批量下载完成!" << std::endl;
        std::wcout << L"成功: " << successCount << L" 个，失败: " << failCount << L" 个" << std::endl;

        return failCount == 0;
    }
};

#endif // FILE_DOWNLOADER_H