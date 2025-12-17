#pragma once
#include <windows.h>
#include <mmsystem.h>
#include <string>
#include <map>
#include <thread>
#include <memory>
#include <atomic>
#include <mutex>
#include <iostream>
#include <random>
#include <queue>
#include <vector>
#include <functional>
#include <condition_variable>

#pragma comment(lib, "winmm.lib")

class MusicPlayer {
private:
    struct PlaybackInfo {
        std::wstring filename;
        int startMs;
        int endMs;
        bool loop;
        int volume;
        std::atomic<bool> stopRequested;
        std::thread playbackThread;

        PlaybackInfo() : startMs(0), endMs(0), loop(false), volume(100), stopRequested(false) {}

        ~PlaybackInfo() {
            stopRequested = true;
            if (playbackThread.joinable()) {
                playbackThread.detach();
            }
        }
    };

    std::map<std::wstring, std::shared_ptr<PlaybackInfo>> activePlaybacks;
    std::mutex playbackMutex;

    // 音效池相关
    struct SoundEffect {
        std::wstring filename;
        int volume;
        bool isPlaying;
    };

    std::map<std::wstring, SoundEffect> soundEffects;
    std::queue<std::wstring> availableChannels;
    const int MAX_CONCURRENT_SOUNDS = 1024;

    // 活跃音效计数器
    std::atomic<int> activeSoundCount{ 0 };

    // 线程池相关
    std::vector<std::thread> workerThreads;
    std::queue<std::function<void()>> soundTasks;
    std::mutex taskMutex;
    std::condition_variable taskCV;
    std::atomic<bool> poolStopRequested{ false };
    const int THREAD_POOL_SIZE = 128;

    std::wstring generateAlias() {
        static std::random_device rd;
        static std::mt19937 gen(rd());
        static std::uniform_int_distribution<int> dis(1000, 9999);
        return L"alias_" + std::to_wstring(dis(gen));
    }

    void playbackWorker(std::shared_ptr<PlaybackInfo> playback, const std::wstring& id);
    void workerThreadFunction();
    void initializeThreadPool();
    void shutdownThreadPool();

    // 辅助函数：将窄字符串转换为宽字符串
    std::wstring stringToWstring(const std::string& str) {
        if (str.empty()) return L"";
        int size_needed = MultiByteToWideChar(CP_UTF8, 0, &str[0], (int)str.size(), NULL, 0);
        std::wstring wstr(size_needed, 0);
        MultiByteToWideChar(CP_UTF8, 0, &str[0], (int)str.size(), &wstr[0], size_needed);
        return wstr;
    }

    // 辅助函数：执行MCI命令
    bool executeMCICommand(const std::wstring& command) {
        MCIERROR error = mciSendString(command.c_str(), NULL, 0, NULL);
        if (error != 0) {
            wchar_t errorMsg[256];
            mciGetErrorString(error, errorMsg, 256);
            std::wcerr << L"MCI Error: " << errorMsg << L" (Command: " << command << L")" << std::endl;
            return false;
        }
        return true;
    }

    // 清理可能泄漏的通道（私有方法）
    void cleanupLeakedChannels();

public:
    MusicPlayer() {
        // 初始化音效通道
        for (int i = 0; i < MAX_CONCURRENT_SOUNDS; ++i) {
            availableChannels.push(L"sfx_channel_" + std::to_wstring(i));
        }
        // 初始化线程池
        initializeThreadPool();
    }

    ~MusicPlayer() {
        stopAll();
        shutdownThreadPool();
        // 关闭所有音效
        for (auto& sfx : soundEffects) {
            executeMCICommand(L"close " + sfx.first);
        }
    }

    // 禁止拷贝
    MusicPlayer(const MusicPlayer&) = delete;
    MusicPlayer& operator=(const MusicPlayer&) = delete;

    // 音乐播放方法
    bool play(const std::string& id, const std::string& filename,
        int startMs = 0, int endMs = 0, bool loop = false, int volume = 100);

    void stop(const std::string& id);
    void stopAll();
    bool setVolume(const std::string& id, int volume);
    bool isPlaying(const std::string& id);

    // 音效播放方法
    bool playSoundEffect(const std::string& filename, int volume = 100);
    void preloadSoundEffect(const std::string& key, const std::string& filename);
    void stopAllSoundEffects();

    // 获取音效池剩余通道数
    int getAvailableSoundChannels() {
        std::lock_guard<std::mutex> lock(playbackMutex);
        return static_cast<int>(availableChannels.size());
    }

    // 获取音效池总容量
    int getMaxSoundChannels() const {
        return MAX_CONCURRENT_SOUNDS;
    }

    // 获取活跃音效数量
    int getActiveSoundCount() const {
        return activeSoundCount.load();
    }

    // 内存监控
    void printMemoryUsage();
};