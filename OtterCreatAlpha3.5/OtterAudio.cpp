#include "OtterAudio.h"
#include <atomic>

bool MusicPlayer::play(const std::string& id, const std::string& filename,
    int startMs, int endMs, bool loop, int volume) {

    std::wstring wid = stringToWstring(id);
    std::wstring wfilename = stringToWstring(filename);

    // 停止已存在的播放
    stop(id);

    auto playback = std::make_shared<PlaybackInfo>();
    playback->filename = wfilename;
    playback->startMs = startMs;
    playback->endMs = endMs;
    playback->loop = loop;
    playback->volume = std::fmax(0, std::fmin(100, volume));
    playback->stopRequested = false;

    {
        std::lock_guard<std::mutex> lock(playbackMutex);
        activePlaybacks[wid] = playback;
    }

    // 启动播放线程
    playback->playbackThread = std::thread(&MusicPlayer::playbackWorker, this, playback, wid);
    return true;
}

void MusicPlayer::stop(const std::string& id) {
    std::wstring wid = stringToWstring(id);
    std::shared_ptr<PlaybackInfo> playback;

    {
        std::lock_guard<std::mutex> lock(playbackMutex);
        auto it = activePlaybacks.find(wid);
        if (it != activePlaybacks.end()) {
            playback = it->second;
            activePlaybacks.erase(it);
        }
    }

    if (playback) {
        playback->stopRequested = true;
        if (playback->playbackThread.joinable()) {
            playback->playbackThread.join();
        }
    }
}

void MusicPlayer::stopAll() {
    std::map<std::wstring, std::shared_ptr<PlaybackInfo>> playbacksCopy;

    {
        std::lock_guard<std::mutex> lock(playbackMutex);
        playbacksCopy = activePlaybacks;
        activePlaybacks.clear();
    }

    for (auto& [wid, playback] : playbacksCopy) {
        playback->stopRequested = true;
        if (playback->playbackThread.joinable()) {
            playback->playbackThread.join();
        }
    }
}

bool MusicPlayer::setVolume(const std::string& id, int volume) {
    std::wstring wid = stringToWstring(id);
    std::lock_guard<std::mutex> lock(playbackMutex);
    auto it = activePlaybacks.find(wid);
    if (it != activePlaybacks.end()) {
        it->second->volume = std::fmax(0, std::fmin(100, volume));
        return true;
    }
    return false;
}

bool MusicPlayer::isPlaying(const std::string& id) {
    std::wstring wid = stringToWstring(id);
    std::lock_guard<std::mutex> lock(playbackMutex);
    return activePlaybacks.find(wid) != activePlaybacks.end();
}

// 线程池初始化
void MusicPlayer::initializeThreadPool() {
    poolStopRequested = false;
    for (int i = 0; i < THREAD_POOL_SIZE; ++i) {
        workerThreads.emplace_back(&MusicPlayer::workerThreadFunction, this);
    }
}

void MusicPlayer::shutdownThreadPool() {
    {
        std::lock_guard<std::mutex> lock(taskMutex);
        poolStopRequested = true;
    }
    taskCV.notify_all();

    for (auto& thread : workerThreads) {
        if (thread.joinable()) {
            thread.join();
        }
    }
    workerThreads.clear();
}

void MusicPlayer::workerThreadFunction() {
    while (true) {
        std::function<void()> task;

        {
            std::unique_lock<std::mutex> lock(taskMutex);
            taskCV.wait(lock, [this]() {
                return poolStopRequested || !soundTasks.empty();
                });

            if (poolStopRequested && soundTasks.empty()) {
                return;
            }

            if (!soundTasks.empty()) {
                task = std::move(soundTasks.front());
                soundTasks.pop();
            }
        }

        if (task) {
            task();
        }
    }
}

// 使用线程池播放音效
bool MusicPlayer::playSoundEffect(const std::string& filename, int volume) {
    std::lock_guard<std::mutex> lock(playbackMutex);

    if (availableChannels.empty()) {
        cleanupLeakedChannels();
        if (availableChannels.empty()) {
            return false;
        }
    }

    std::wstring channel = availableChannels.front();
    availableChannels.pop();

    std::wstring wfilename = stringToWstring(filename);

    // 检查文件是否存在
    DWORD fileAttributes = GetFileAttributes(wfilename.c_str());
    if (fileAttributes == INVALID_FILE_ATTRIBUTES) {
        availableChannels.push(channel);
        return false;
    }

    // 创建任务并提交到线程池
    auto soundTask = [this, channel, wfilename, volume]() {
        // 打开音频文件
        std::wstring openCmd = L"open \"" + wfilename + L"\" type mpegvideo alias " + channel;
        if (!executeMCICommand(openCmd)) {
            std::lock_guard<std::mutex> lock(playbackMutex);
            availableChannels.push(channel);
            return;
        }

        // 设置音量
        int mciVolume = volume * 10;
        std::wstring volumeCmd = L"setaudio " + channel + L" volume to " + std::to_wstring(mciVolume);
        executeMCICommand(volumeCmd);

        // 播放音效
        std::wstring playCmd = L"play " + channel + L" from 0";
        if (!executeMCICommand(playCmd)) {
            executeMCICommand(L"close " + channel);
            std::lock_guard<std::mutex> lock(playbackMutex);
            availableChannels.push(channel);
            return;
        }

        // 更新活跃音效计数
        activeSoundCount++;

        // 监控播放状态（使用轮询而非线程等待）
        const int maxChecks = 200;
        int checkCount = 0;

        do {
            Sleep(50);
            wchar_t status[128] = { 0 };
            std::wstring statusCmd = L"status " + channel + L" mode";
            mciSendString(statusCmd.c_str(), status, sizeof(status) / sizeof(wchar_t), NULL);

            if (wcscmp(status, L"playing") != 0) {
                break;
            }

            checkCount++;
        } while (checkCount < maxChecks);

        // 清理资源
        executeMCICommand(L"stop " + channel);
        executeMCICommand(L"close " + channel);

        // 更新活跃音效计数
        activeSoundCount--;

        // 回收通道
        std::lock_guard<std::mutex> lock(playbackMutex);
        availableChannels.push(channel);
        };

    // 提交任务到线程池
    {
        std::lock_guard<std::mutex> lock(taskMutex);
        soundTasks.push(soundTask);
    }
    taskCV.notify_one();

    return true;
}

// 清理可能泄漏的通道
void MusicPlayer::cleanupLeakedChannels() {
    std::vector<std::wstring> leakedChannels;

    for (int i = 0; i < MAX_CONCURRENT_SOUNDS; ++i) {
        std::wstring channel = L"sfx_channel_" + std::to_wstring(i);

        // 尝试关闭该通道（如果它还在使用）
        std::wstring statusCmd = L"status " + channel + L" mode";
        wchar_t status[128] = { 0 };

        if (mciSendString(statusCmd.c_str(), status, sizeof(status) / sizeof(wchar_t), NULL) == 0) {
            // 如果设备存在，强制关闭
            executeMCICommand(L"close " + channel);
            leakedChannels.push_back(channel);
        }
        else {
            // 设备不存在，说明通道是空闲的
            leakedChannels.push_back(channel);
        }
    }

    // 重新填充可用通道队列
    for (const auto& channel : leakedChannels) {
        availableChannels.push(channel);
    }

    std::wcout << L"Cleaned up " << leakedChannels.size() << L" sound channels" << std::endl;
}

void MusicPlayer::preloadSoundEffect(const std::string& key, const std::string& filename) {
    std::lock_guard<std::mutex> lock(playbackMutex);
    std::wstring wkey = stringToWstring(key);
    std::wstring wfilename = stringToWstring(filename);

    soundEffects[wkey] = { wfilename, 100, false };
}

void MusicPlayer::stopAllSoundEffects() {
    std::lock_guard<std::mutex> lock(playbackMutex);

    // 清空通道队列并重新初始化
    while (!availableChannels.empty()) {
        availableChannels.pop();
    }

    for (int i = 0; i < MAX_CONCURRENT_SOUNDS; ++i) {
        std::wstring channel = L"sfx_channel_" + std::to_wstring(i);
        executeMCICommand(L"close " + channel);
        availableChannels.push(channel);
    }

    // 重置活跃音效计数
    activeSoundCount = 0;
}

// 播放工作线程
void MusicPlayer::playbackWorker(std::shared_ptr<PlaybackInfo> playback, const std::wstring& wid) {
    std::wstring alias = generateAlias();
    bool firstPlay = true;

    do {
        if (!firstPlay) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
        firstPlay = false;

        // 打开音频文件
        std::wstring openCommand = L"open \"" + playback->filename + L"\" type mpegvideo alias " + alias;
        if (!executeMCICommand(openCommand)) {
            // 尝试其他文件类型
            openCommand = L"open \"" + playback->filename + L"\" alias " + alias;
            if (!executeMCICommand(openCommand)) {
                std::wcout << L"Failed to open audio file: " << playback->filename << std::endl;
                break;
            }
        }

        // 设置音量
        int mciVolume = playback->volume * 10;
        std::wstring volumeCommand = L"setaudio " + alias + L" volume to " + std::to_wstring(mciVolume);
        executeMCICommand(volumeCommand);

        // 设置起始位置
        if (playback->startMs > 0) {
            std::wstring seekCommand = L"seek " + alias + L" to " + std::to_wstring(playback->startMs);
            executeMCICommand(seekCommand);
        }

        // 播放命令
        std::wstring playCommand = L"play " + alias;
        if (playback->endMs > playback->startMs && playback->endMs > 0) {
            playCommand += L" from " + std::to_wstring(playback->startMs) +
                L" to " + std::to_wstring(playback->endMs);
        }

        if (playback->loop && !playback->stopRequested) {
            playCommand += L" repeat";
        }

        if (!executeMCICommand(playCommand)) {
            executeMCICommand(L"close " + alias);
            break;
        }

        // 监控播放状态
        while (!playback->stopRequested) {
            wchar_t status[128] = { 0 };
            std::wstring statusCommand = L"status " + alias + L" mode";
            mciSendString(statusCommand.c_str(), status, sizeof(status) / sizeof(wchar_t), NULL);

            if (wcscmp(status, L"playing") != 0) {
                break;
            }

            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }

        // 停止并关闭
        executeMCICommand(L"stop " + alias);
        executeMCICommand(L"close " + alias);

        if (playback->stopRequested) {
            break;
        }

    } while (playback->loop && !playback->stopRequested);

    // 从活动播放列表中移除
    {
        std::lock_guard<std::mutex> lock(playbackMutex);
        auto it = activePlaybacks.find(wid);
        if (it != activePlaybacks.end() && it->second == playback) {
            activePlaybacks.erase(it);
        }
    }

    std::wcout << L"Audio playback finished for: " << wid << std::endl;
}

// 内存监控
void MusicPlayer::printMemoryUsage() {
    MEMORYSTATUSEX memInfo;
    memInfo.dwLength = sizeof(MEMORYSTATUSEX);
    GlobalMemoryStatusEx(&memInfo);
    std::wcout << L"Memory usage: " << memInfo.dwMemoryLoad << L"%" << std::endl;
    std::wcout << L"Active sounds: " << getActiveSoundCount() << std::endl;
    std::wcout << L"Available channels: " << getAvailableSoundChannels() << std::endl;
    std::wcout << L"Thread pool threads: " << workerThreads.size() << std::endl;
    std::wcout << L"Pending sound tasks: " << soundTasks.size() << std::endl;
}