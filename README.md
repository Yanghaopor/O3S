# O3S (Otter Smart System) Project

这是一个基于 C++ 和 WebView2 的智能桌面助手项目，集成了 Live2D 虚拟形象和 AI 大语言模型。

## 📋 目录
- [项目简介](#项目简介)
- [环境要求](#环境要求)
- [如何配置](#如何配置)
- [功能特性](#功能特性)
- [注意事项](#注意事项)
- [文件结构](#文件结构)

## 📖 项目简介
O3S 是一个桌面伴侣应用，它拥有一个可爱的 Live2D 形象（默认名为“喵娘”），能够与用户进行对话，并执行一些简单的桌面任务。
它使用了 WebView2 技术将 Web 前端（Live2D 渲染、消息气泡）嵌入到透明的 C++ 窗口中。
核心 AI 逻辑由 PowerAgent 驱动，支持通过 API 连接到各种 LLM（如 DeepSeek, OpenAI 等）。

## 💻 环境要求
- **操作系统**: Windows 10/11 (x64)
- **运行时**:
  - Microsoft Edge WebView2 Runtime (通常 Windows 10/11 已内置)
  - **Python 3.x**: 用于执行 AI 生成的脚本任务（如获取时间、天气、爬虫等）。
  - **Node.js**: 部分任务可能需要 Node 环境。
  *注：如果检测不到 Python/Node.js，程序会尝试自动下载安装，但建议预先手动安装。*

## ⚙️ 如何配置

首次运行程序后，会自动在根目录下生成 `config` 文件夹和 `datas` 文件夹。

### 1. API 与 模型配置
打开 `config/api_config.json` 文件进行修改：

```json
{
    "URL": "https://api.deepseek.com",       // API 接口地址
    "KEY": "your_api_key_here",              // 【必须】填入你的 API Key
    "MODLE": "deepseek-chat",                // 模型名称
    "TEMPERATURE": 1.1,                      // 创造力 (0.0 - 2.0)，越高越随机
    "LIVE2D_MODEL_PATH": "./model/shizuku/shizuku.model.json", // Live2D 模型路径
    "USER_CUSTOM_PROMPT": "..."              // 自定义人设提示词
}
```

### 2. 更换 Live2D 模型
1. 将你的 Live2D 模型文件夹放入 `Page/model/` 目录下。
2. 确保模型文件夹内包含 `.model.json` (Cubism 2) 或 `.model3.json` (Cubism 4) 配置文件。
3. 修改 `config/api_config.json` 中的 `LIVE2D_MODEL_PATH` 字段指向该文件。
   - 例如：`./model/Potion-Maker/Pio/index.json`

### 3. 表情包 (BQB)
- 将图片文件放入 `Page/BQB/` 文件夹。
- 在 `USER_CUSTOM_PROMPT` 中可以教 AI 使用这些表情，格式为 `BQB/文件名`。

## ✨ 功能特性
- **透明窗口**: 只有角色和气泡可见，不遮挡壁纸。
- **智能对话**:
  - 支持 Markdown 渲染（代码高亮、列表、引用）。
  - 支持流式打字机效果。
  - 支持 BQB 表情包显示。
  - 自动平滑滚动。
- **子代理 (Sub-Agent)**:
  - 主 Agent 可以调用子 Agent 编写并执行 Python/系统命令来完成复杂任务（如查询天气、系统时间、文件操作）。
  - 任务执行结果会自动反馈给主 Agent。

## ⚠️ 注意事项
1. **路径问题**: 
   - 尽量不要将项目放在包含中文或特殊字符的路径下，以免 WebView2 或 Python 脚本执行出错。
   - 配置文件中的路径请使用正斜杠 `/` 或转义的反斜杠 `\\`。
2. **API 额度**: 请确保你的 API Key 有余额，否则无法对话。
3. **依赖安装**:
   - 程序内置了自动安装 Python/Node 的逻辑，但依赖于网络环境（默认中国镜像）。如果下载失败，请手动安装并添加到环境变量 Path 中。
   - `cmd` 中使用 `python` 或 `py` 命令应能正常响应。
4. **窗口穿透**:
   - 如果发现鼠标无法点击角色，可能是窗口穿透区域计算有误，请检查 `Main.cpp` 中的 `UpdateWindowPos` 相关逻辑（通常自动处理）。
5. **调试模式**:
   - 如果遇到点击无反应，可以在 `Page/index.html` 中将 `const ENABLE_DEBUG = false;` 改为 `true`，开启点击位置可视化。

## 📂 文件结构
```
O3S/
├── Main.cpp                # 程序入口，窗口管理，消息循环
├── Agent.h / PowerAgent.h  # AI 核心逻辑，Prompt 管理
├── ALL.h                   # 全局配置读取，工具函数
├── Page/                   # 前端资源
│   ├── index.html          # 主界面
│   ├── lib/                # Live2D SDK, PIXI.js, Marked.js
│   ├── model/              # Live2D 模型存放处
│   └── BQB/                # 表情包
├── config/                 # 配置文件 (运行时生成)
├── datas/                  # 数据库 (存储历史对话)
└── Task/                   # 子代理生成的脚本和临时文件
```
