# OtterAudio.h 开发手册

## 概述

OtterAudio.h 是 Otter 框架的音频播放插件，提供了基于 Windows MCI (Media Control Interface) 的音乐和音效播放功能。它支持多线程音频播放、音效池管理、音量控制和循环播放等功能。

### 插件依赖关系

- **核心依赖**: Otter.h (必须)
- **音频依赖**: Windows MCI 系统库 (winmm.lib)
- **功能扩展**: 可与其他插件配合使用

### 环境要求

- **开发环境**: Visual Studio 2022
- **C++标准**: C++17
- **NuGet包**: 
  - Microsoft.Web.WebView2
  - Microsoft.Windows.ImplementationLibrary  
  - WebView2.Runtime.X64
- **系统库**: winmm.lib (Windows Multimedia API)

## 类结构

OtterAudio.h 定义了以下核心类：

```cpp
class MusicPlayer {
    // 音频播放器主类
};
```

## 内部数据结构

### PlaybackInfo 结构体

存储单个音频播放的详细信息：

```cpp
struct PlaybackInfo {
    std::wstring filename;       // 音频文件名
    int startMs;                 // 开始时间(毫秒)
    int endMs;                   // 结束时间(毫秒)
    bool loop;                   // 是否循环播放
    int volume;                  // 音量(0-100)
    std::atomic<bool> stopRequested; // 停止请求标志
    std::thread playbackThread;  // 播放线程
};
```

**成员说明**:
- `filename`: 音频文件的完整路径，支持WAV、MP3等格式
- `startMs`: 播放起始位置，0表示从文件开头播放
- `endMs`: 播放结束位置，0表示播放到文件结尾
- `loop`: true表示循环播放，false表示单次播放
- `volume`: 音量级别，范围0-100，100为最大音量
- `stopRequested`: 原子布尔标志，用于安全地停止播放
- `playbackThread`: 独立的播放线程

### SoundEffect 结构体

存储音效信息：

```cpp
struct SoundEffect {
    std::wstring filename;  // 音效文件名
    int volume;            // 音量(0-100)
    bool isPlaying;        // 是否正在播放
};
```

**成员说明**:
- `filename`: 音效文件的完整路径
- `volume`: 音效音量，范围0-100
- `isPlaying`: 标识音效当前是否正在播放

## 核心常量

### 并发限制常量

```cpp
const int MAX_CONCURRENT_SOUNDS = 1024;  // 最大并发音效数
const int THREAD_POOL_SIZE = 128;        // 线程池大小
```

**使用说明**:
- `MAX_CONCURRENT_SOUNDS`: 系统支持的最大同时播放音效数量
- `THREAD_POOL_SIZE`: 音频处理线程池的工作线程数量

## 私有成员变量

### 音频播放管理

```cpp
std::map<std::wstring, std::shared_ptr<PlaybackInfo>> activePlaybacks;
std::mutex playbackMutex;
```

**功能说明**:
- `activePlaybacks`: 使用映射表管理所有活跃的音乐播放实例
- `playbackMutex`: 保护播放状态访问的互斥锁

### 音效池管理

```cpp
std::map<std::wstring, SoundEffect> soundEffects;  // 预加载的音效
std::queue<std::wstring> availableChannels;         // 可用音效通道
std::atomic<int> activeSoundCount{ 0 };           // 活跃音效计数器
```

**功能说明**:
- `soundEffects`: 存储所有预加载的音效资源
- `availableChannels`: 可用音效通道队列，实现音效池管理
- `activeSoundCount`: 原子计数器，跟踪当前活跃音效数量

### 线程池管理

```cpp
std::vector<std::thread> workerThreads;                 // 工作线程
std::queue<std::function<void()>> soundTasks;           // 音效任务队列
std::mutex taskMutex;                                   // 任务队列互斥锁
std::condition_variable taskCV;                         // 任务条件变量
std::atomic<bool> poolStopRequested{ false };           // 线程池停止标志
```

**功能说明**:
- `workerThreads`: 线程池中的工作线程集合
- `soundTasks`: 待执行的音效任务函数队列
- `taskMutex`: 保护任务队列访问的互斥锁
- `taskCV`: 用于线程间同步的条件变量
- `poolStopRequested`: 原子标志，用于安全停止线程池

## 私有辅助方法

### 别名生成器

```cpp
std::wstring generateAlias();
```

**功能**: 生成唯一的音频通道别名
**实现原理**: 使用随机数生成器创建唯一标识符
**返回值**: 格式为 "alias_XXXX" 的唯一字符串

### 字符串转换

```cpp
std::wstring stringToWstring(const std::string& str);
```

**功能**: 将UTF-8字符串转换为宽字符串
**参数**: 
- `str`: 输入的UTF-8字符串

**返回值**: 对应的宽字符串

### MCI命令执行

```cpp
bool executeMCICommand(const std::wstring& command);
```

**功能**: 执行MCI多媒体控制命令
**参数**:
- `command`: MCI命令字符串

**返回值**: 成功返回true，失败返回false并输出错误信息

### 播放工作线程

```cpp
void playbackWorker(std::shared_ptr<PlaybackInfo> playback, const std::wstring& id);
```

**功能**: 音乐播放的工作线程函数
**参数**:
- `playback`: 播放信息共享指针
- `id`: 播放实例标识符

### 线程池函数

```cpp
void workerThreadFunction();
void initializeThreadPool();
void shutdownThreadPool();
void cleanupLeakedChannels();
```

**功能说明**:
- `workerThreadFunction`: 工作线程的主循环函数
- `initializeThreadPool`: 初始化线程池
- `shutdownThreadPool`: 关闭线程池
- `cleanupLeakedChannels`: 清理可能泄漏的音频通道

## 公共接口

### 构造函数和析构函数

```cpp
MusicPlayer();
~MusicPlayer();
```

**构造函数功能**:
- 初始化音效通道池（1024个通道）
- 初始化线程池（128个工作线程）
- 设置音效池管理结构

**析构函数功能**:
- 停止所有播放
- 关闭线程池
- 清理所有音效资源

### 拷贝控制

```cpp
MusicPlayer(const MusicPlayer&) = delete;
MusicPlayer& operator=(const MusicPlayer&) = delete;
```

**设计原理**:
- 禁止拷贝构造和拷贝赋值，确保音频资源的唯一所有权
- 符合RAII原则，避免资源管理问题

### 音乐播放方法

#### 播放音乐

```cpp
bool play(const std::string& id, const std::string& filename,
          int startMs = 0, int endMs = 0, bool loop = false, int volume = 100);
```

**参数说明**:
- `id`: 播放实例的唯一标识符
- `filename`: 音频文件路径（支持相对路径和绝对路径）
- `startMs`: 开始播放位置，毫秒为单位（默认0）
- `endMs`: 结束播放位置，毫秒为单位（默认0，表示文件结尾）
- `loop`: 是否循环播放（默认false）
- `volume`: 音量级别，0-100范围（默认100）

**返回值**: 成功返回true，失败返回false

**支持格式**: WAV, MP3, MIDI, WMA 等Windows MCI支持的格式

#### 停止播放

```cpp
void stop(const std::string& id);
void stopAll();
```

**功能说明**:
- `stop`: 停止指定ID的播放实例
- `stopAll`: 停止所有音乐和音效播放

#### 音量控制

```cpp
bool setVolume(const std::string& id, int volume);
```

**参数说明**:
- `id`: 播放实例标识符
- `volume`: 音量级别，0-100范围

**返回值**: 成功返回true，失败返回false

#### 播放状态检查

```cpp
bool isPlaying(const std::string& id);
```

**功能**: 检查指定ID的播放实例是否正在播放
**返回值**: 正在播放返回true，否则返回false

### 音效播放方法

#### 播放音效

```cpp
bool playSoundEffect(const std::string& filename, int volume = 100);
```

**参数说明**:
- `filename`: 音效文件路径
- `volume`: 音效音量，0-100范围（默认100）

**返回值**: 成功返回true，失败返回false（通常由于音效池已满）

**实现原理**:
- 从音效池获取可用通道
- 设置音效参数
- 通过线程池异步播放

#### 预加载音效

```cpp
void preloadSoundEffect(const std::string& key, const std::string& filename);
```

**参数说明**:
- `key`: 音效资源的键名
- `filename`: 音效文件路径

**功能**: 预加载音效文件到内存，减少播放时的加载延迟

#### 停止所有音效

```cpp
void stopAllSoundEffects();
```

**功能**: 立即停止所有正在播放的音效

### 状态监控方法

#### 获取音效池状态

```cpp
int getAvailableSoundChannels();
int getMaxSoundChannels() const;
int getActiveSoundCount() const;
```

**功能说明**:
- `getAvailableSoundChannels`: 获取当前可用音效通道数量
- `getMaxSoundChannels`: 获取音效池总容量（1024）
- `getActiveSoundCount`: 获取当前活跃音效数量

#### 内存使用监控

```cpp
void printMemoryUsage();
```

**功能**: 打印当前音频系统的内存使用情况，用于调试和性能监控

## 实现原理

### MCI多媒体控制接口

OtterAudio.h 使用 Windows MCI (Media Control Interface) 作为底层音频播放引擎：

1. **命令执行**: 通过 `mciSendString` 函数发送MCI命令
2. **错误处理**: 使用 `mciGetErrorString` 获取错误信息
3. **资源管理**: 每个音频实例使用独立的MCI设备

### 线程池架构

采用生产者-消费者模式的线程池：

1. **任务队列**: 使用 `std::queue` 存储音效播放任务
2. **工作线程**: 128个线程处理音效播放请求
3. **同步机制**: 使用互斥锁和条件变量保证线程安全

### 音效池管理

实现高效的音效资源管理：

1. **通道复用**: 1024个音效通道循环使用
2. **预加载机制**: 支持音效文件预加载减少延迟
3. **并发控制**: 原子计数器跟踪活跃音效数量

### 内存管理

1. **智能指针**: 使用 `std::shared_ptr` 管理播放实例
2. **RAII原则**: 构造函数初始化资源，析构函数清理资源
3. **线程安全**: 所有共享数据访问都通过互斥锁保护

## 使用范例

### 基本音乐播放

```cpp
#include "OtterAudio.h"

// 创建音乐播放器实例
MusicPlayer audioPlayer;

// 播放背景音乐
audioPlayer.play("bgm", "music/background.mp3", 0, 0, true, 80);

// 播放音效
audioPlayer.playSoundEffect("sfx/explosion.wav", 100);

// 控制音量
audioPlayer.setVolume("bgm", 50);

// 检查播放状态
if (audioPlayer.isPlaying("bgm")) {
    std::cout << "背景音乐正在播放" << std::endl;
}

// 停止播放
audioPlayer.stop("bgm");
```

### 高级音乐控制

```cpp
// 播放指定区间的音乐
audioPlayer.play("intro", "music/intro.mp3", 5000, 15000, false, 100);

// 预加载常用音效
audioPlayer.preloadSoundEffect("jump", "sfx/jump.wav");
audioPlayer.preloadSoundEffect("collect", "sfx/collect.wav");

// 播放预加载音效
audioPlayer.playSoundEffect("jump", 80);

// 监控系统状态
std::cout << "可用音效通道: " << audioPlayer.getAvailableSoundChannels() << std::endl;
std::cout << "活跃音效数量: " << audioPlayer.getActiveSoundCount() << std::endl;

// 打印内存使用情况
audioPlayer.printMemoryUsage();
```

### 游戏音频系统集成

```cpp
class GameAudioSystem {
private:
    MusicPlayer player;
    std::map<std::string, std::string> soundMap;
    
public:
    GameAudioSystem() {
        // 初始化音效映射
        soundMap["player_jump"] = "sfx/jump.wav";
        soundMap["player_hurt"] = "sfx/hurt.wav";
        soundMap["enemy_death"] = "sfx/enemy_death.wav";
        
        // 预加载所有音效
        for (const auto& pair : soundMap) {
            player.preloadSoundEffect(pair.first, pair.second);
        }
    }
    
    void playSound(const std::string& soundId, int volume = 100) {
        if (soundMap.find(soundId) != soundMap.end()) {
            player.playSoundEffect(soundMap[soundId], volume);
        }
    }
    
    void playMusic(const std::string& musicId, bool loop = true) {
        std::string filename = "music/" + musicId + ".mp3";
        player.play(musicId, filename, 0, 0, loop, 70);
    }
    
    void setMusicVolume(const std::string& musicId, int volume) {
        player.setVolume(musicId, volume);
    }
    
    void stopMusic(const std::string& musicId) {
        player.stop(musicId);
    }
};
```

## 插件集成说明

### 依赖关系管理

OtterAudio.h 需要以下支持：

1. **Otter.h**: 核心窗口管理功能（必须）
2. **Windows MCI**: 系统多媒体库（自动链接）
3. **C++17**: 标准库特性支持

### 初始化顺序

```cpp
// 1. 初始化Otter核心
Otter::OtterWindow mainWindow;
mainWindow.Create(L"Main Window", 800, 600);

// 2. 创建音频播放器
MusicPlayer audioPlayer;

// 3. 播放音频
audioPlayer.play("background", "music/bgm.mp3", 0, 0, true, 80);

// 4. 在主循环中处理音频消息
while (mainWindow.IsRunning()) {
    // 处理窗口消息
    mainWindow.ProcessMessages();
    
    // 可以在这里添加音频状态检查或控制
    if (needToChangeVolume) {
        audioPlayer.setVolume("background", newVolume);
    }
}

// 5. 程序退出时自动清理音频资源
```

## 性能优化建议

1. **音效预加载**: 对常用音效进行预加载减少播放延迟
2. **通道复用**: 合理设置音效池大小，避免频繁创建销毁
3. **线程池调优**: 根据系统CPU核心数调整线程池大小
4. **资源监控**: 定期检查音效通道使用情况，避免资源泄漏
5. **格式选择**: 使用WAV格式获得最佳播放性能

## 常见问题解答

### Q: 音频播放没有声音怎么办？
A: 检查音频文件路径是否正确，文件格式是否支持，以及系统音量设置。

### Q: 如何支持更多音频格式？
A: Windows MCI支持多种格式，确保系统已安装相应的解码器。

### Q: 音效播放有延迟怎么办？
A: 使用预加载功能减少加载时间，或考虑使用更高效的音频库。

### Q: 如何实现3D音效？
A: 当前版本不支持3D音效，可以考虑扩展或使用专业音频库。

### Q: 多线程播放是否安全？
A: 是的，所有共享数据访问都通过互斥锁保护，确保线程安全。

## 版本兼容性

- 需要 Windows 7 及以上版本
- 支持所有Windows MCI兼容的音频格式
- 与 Otter.h 核心库完全兼容
- 需要 C++17 标准特性支持

## 总结

OtterAudio.h 提供了强大而灵活的音频播放功能，支持音乐和音效的并发播放、音量控制、循环播放等特性。通过线程池和音效池的优化设计，能够高效处理大量音频播放请求，适合游戏和多媒体应用程序使用。插件化的设计使得它可以轻松集成到Otter框架中，为应用程序添加完整的音频支持。