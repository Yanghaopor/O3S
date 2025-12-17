#include "ALL.h"
#include "PowerAgent.h"
#include <mutex>

// Live2D 模型路径 (from ALL.h)
extern std::string Live2DModelPath;

//https://appassets/

//--标志位--
std::atomic<bool>Flag2{true};
std::atomic<bool>Flag3{true};

//全局变量区域
int screenwidth = GetSystemMetrics(SM_CXFULLSCREEN); //获取系统窗口大小
int screenheight = GetSystemMetrics(SM_CYFULLSCREEN); 
int MainWinWith; //主窗口宽
int MainWinTall; //主窗口高
struct Pox { //设置主窗口坐标
    int x;
    int y;
}MainPox;

// 全局 Agent 实例
std::unique_ptr<PowerAgent::Agent> GlobalAgent;

// 线程安全的 AI 回复消息队列
std::string g_PendingAIResponse;
std::mutex g_ResponseMutex;

// 用户交互时间追踪
std::mutex g_InteractionMutex;
std::chrono::steady_clock::time_point g_LastInteractionTime = std::chrono::steady_clock::now();
bool g_IdleGreeted = false; // 是否已经触发过闲置问候

// 控制台消息循环 (仅输出，禁用输入)
void ConsoleLoop() {
    std::cout << "Console Loop Started. Input is disabled here. Please use the Input Window." << std::endl;

    while (Flag2) { // 使用 Flag2 作为退出条件
        // 0. 检查闲置时间
        if (GlobalAgent) {
            std::lock_guard<std::mutex> lock(g_InteractionMutex);
            auto now = std::chrono::steady_clock::now();
            auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(now - g_LastInteractionTime).count();
            
            if (elapsed > 300 && !g_IdleGreeted) {
                g_IdleGreeted = true; // 标记为已触发，避免重复触发
                
                // 获取当前系统时间
                auto sysNow = std::chrono::system_clock::now();
                std::time_t now_c = std::chrono::system_clock::to_time_t(sysNow);
                std::tm now_tm;
                localtime_s(&now_tm, &now_c);
                std::stringstream ss;
                ss << std::put_time(&now_tm, "%Y-%m-%d %H:%M:%S");
                
                std::string msg = "[SYSTEM]: User has been idle for over 300 seconds. Current Time: " + ss.str() + ". Please say hello to the user or show some concern (e.g. ask if they are busy or tired).";
                std::cout << "\n[IDLE TRIGGER]: " << msg << std::endl;
                GlobalAgent->AddEvent(msg);
            }
        }

        // 1. 轮询检查 Agent 是否有待处理的后台消息
        if (GlobalAgent && GlobalAgent->HasPendingEvents()) {
            // 触发 Chat 处理 SYSTEM 消息（传入空字符串表示仅处理栈）
            std::string response = GlobalAgent->Chat("");
            
            if (!response.empty()) {
                std::cout << "\n[MYSELF]: " << response << std::endl;
                
                // 将回复存入全局队列，等待主线程发送给前端
                std::lock_guard<std::mutex> lock(g_ResponseMutex);
                g_PendingAIResponse = response;
            }
        }

        // 2. 简单的休眠，降低 CPU 占用
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
}

//--定义函数--
int Winc2(); //输入窗口
int Winc3(); //Messge窗口

//-- O3S 项目入口 --//
int main() {
	SetUTF8outLoceale();// 设置控制台输出为UTF-8编码
	if (!_InitEnvironment())return -1; // 初始化运行环境
	if (!_AllInit()) {
		std::cout << _u8("初始化失败，程序即将退出！") << std::endl;
		return -1;
	}
	std::cout << _u8("初始化成功，欢迎使用O3S！") << std::endl;
	std::cout << _u8("配置文件读取成功，检查你的初始配置文件:") << std::endl;
	std::cout << "APIurl:" << API << std::endl;
	std::cout << "APIkey:" << APIKey << std::endl;
	std::cout << "Model:" << Model << std::endl;

    // 初始化 GlobalAgent
    GlobalAgent = std::make_unique<PowerAgent::Agent>();

	//---创建窗口---
	std::unique_ptr<Otter::OtterWindow>winc = std::make_unique<Otter::OtterWindow>(600, 400, L"OtterWinc", L"classWOC",Otter::ALWAYS_ON_TOP|Otter::BORDERLESS|Otter::LAYERED); //创建窗口类实例
	if(!winc->Create())return -1; //创建窗口
	winc->SetLayeredAttributes(255, RGB(0, 0, 0), LWA_COLORKEY);//使用颜色键
	winc->EnableMousePenetration(false);
	//winc->EnableBorderlessGlass();
   
	std::unique_ptr<Otter::Graphics2D::Renderer>rnd = std::make_unique<Otter::Graphics2D::Renderer>(); //创建渲染器
	if (!rnd->Initialize(winc.get()))return -1; //初始化渲染器
	rnd->EnableTransparency(true, Otter::Graphics2D::Colors::Black());

    RECT rect{ 0,0,winc->GetWide(),winc->GetTall() }; //获取窗口大小
    OtterWeb::OtterWebView2Renderer webview(winc->GetHwnd(), rect, rnd.get()); //创建WebView2渲染器

	//设置窗口绘制回调函数
    // 拖动相关的静态变量
    static bool isDragging = false;
    static POINT lastMousePos = { 0, 0 };
    static POINT initialWindowPos = { 0, 0 };

    // 启动 ConsoleLoop 线程
    std::thread consoleThread(ConsoleLoop);
    consoleThread.detach();

	winc->SetDrawCallback([&](HDC hdc) {
		if (!rnd->BeginFrame())return;//开始渲染帧
        
        // --- 注入 Live2D 模型路径 ---
        // 尝试多次注入以确保成功，因为页面加载时间不确定
        static int frameCount = 0;
        static int injectAttempts = 0;
        const int MAX_ATTEMPTS = 10; // 尝试10次
        const int RETRY_INTERVAL = 60; // 每60帧(约1秒)重试一次
        
        frameCount++;

        // 延迟 30 帧开始，然后每隔 RETRY_INTERVAL 帧尝试一次
        if (injectAttempts < MAX_ATTEMPTS && frameCount > 30 && (frameCount % RETRY_INTERVAL == 0)) {
            injectAttempts++;
            // std::cout << "[Attempt " << injectAttempts << "/" << MAX_ATTEMPTS << "] Injecting Live2D Model Path: " << Live2DModelPath << std::endl;

            // 将反斜杠转换为正斜杠，防止 JS 转义问题
            std::string safePath = Live2DModelPath;
            std::replace(safePath.begin(), safePath.end(), '\\', '/');
            
            // 调用 JS 函数 setLive2DModel
            std::string script = 
                "if (window.setLive2DModel) { "
                "   window.setLive2DModel('" + safePath + "'); "
                "} else {"
                // "   console.log('window.setLive2DModel not ready yet');"
                "}";
            
            // 转换为 wstring
            int size_needed = MultiByteToWideChar(CP_UTF8, 0, script.c_str(), (int)script.size(), NULL, 0);
            std::wstring wscript(size_needed, 0);
            MultiByteToWideChar(CP_UTF8, 0, script.c_str(), (int)script.size(), &wscript[0], size_needed);
            
            webview.ExecuteScript(wscript);
        }

		rnd->Clear(D2D1::ColorF(0, 0, 0, 1)); // 清除背景，Alpha=1（完全透明，取决于SetLayeredAttributes）

        // 获取窗口尺寸
        float winW = (float)winc->GetWide();
        float winH = (float)winc->GetTall();

        // 按钮大小和位置 (右上角，百分比布局)
        float btnSize = winH * 0.05f; // 按钮高度占窗口高度的5%
        if (btnSize < 20.0f) btnSize = 20.0f; // 最小尺寸限制
        
        float padding = 10.0f;
        float btnX = winW - btnSize - padding;
        float btnY = padding;

        // 绘制拖动按钮 (非透明，确保能捕获鼠标)
        // 使用半透明白色背景，既能看到又不太突兀
        D2D1_COLOR_F btnColor = D2D1::ColorF(0.2f, 0.2f, 0.2f, 0.8f); 
        rnd->FillRoundedRect(btnX, btnY, btnSize, btnSize, 5.0f, btnColor);
        rnd->DrawRoundedRect(btnX, btnY, btnSize, btnSize, 5.0f, D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.5f), 2.0f);

        // 绘制十字箭头标识
        D2D1_COLOR_F arrowColor = D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.9f);
        float centerX = btnX + btnSize / 2.0f;
        float centerY = btnY + btnSize / 2.0f;
        float arrowLen = btnSize * 0.3f;
        
        // 横线
        rnd->DrawLine(centerX - arrowLen, centerY, centerX + arrowLen, centerY, arrowColor, 2.0f);
        // 竖线
        rnd->DrawLine(centerX, centerY - arrowLen, centerX, centerY + arrowLen, arrowColor, 2.0f);
        // 箭头尖端 (可选，简化为一个十字也足以表达意图)

        // --- 拖动逻辑处理 ---
        POINT cursorPos;
        GetCursorPos(&cursorPos); // 获取屏幕坐标

        // 将屏幕坐标转换为窗口客户区坐标以检测点击
        POINT clientPos = cursorPos;
        ScreenToClient(winc->GetHwnd(), &clientPos);

        bool isHover = (clientPos.x >= btnX && clientPos.x <= (btnX + btnSize) &&
                        clientPos.y >= btnY && clientPos.y <= (btnY + btnSize));
        
        // 检测鼠标左键状态 (GetAsyncKeyState 返回最高位为1表示按下)
        bool isLeftDown = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;

        if (isLeftDown) {
            if (!isDragging && isHover) {
                // 开始拖动
                isDragging = true;
                lastMousePos = cursorPos;
                
                // 记录初始窗口位置
                RECT winRect;
                GetWindowRect(winc->GetHwnd(), &winRect);
                initialWindowPos = { winRect.left, winRect.top };
            }
            else if (isDragging) {
                // 正在拖动
                int deltaX = cursorPos.x - lastMousePos.x;
                int deltaY = cursorPos.y - lastMousePos.y;

                // 更新窗口位置
                // 注意：这里直接设置新位置，不需要累加，因为是基于上一帧的位置
                // 但为了平滑，最好是基于每一帧的增量更新
                
                // 获取当前窗口位置
                RECT currentWinRect;
                GetWindowRect(winc->GetHwnd(), &currentWinRect);
                
                winc->SetPosition(currentWinRect.left + deltaX, currentWinRect.top + deltaY);
                
                // 更新上一帧鼠标位置
                lastMousePos = cursorPos;
            }
        } else {
            // 鼠标松开，停止拖动
            isDragging = false;
        }

        //获取窗口大小坐标实时
        MainWinWith = winc->GetWide();
        MainWinTall = winc->GetTall();
        

        //获取窗口大小坐标实时 
        MainWinWith = winc->GetWide();
        MainWinTall = winc->GetTall();
        RECT WinRect;
        GetWindowRect(winc->GetHwnd(), &WinRect);
        MainPox.x = WinRect.left;
        MainPox.y = WinRect.top;

        // 计算鼠标在窗口内的相对坐标
        POINT mousePt;
        GetCursorPos(&mousePt);
        ScreenToClient(winc->GetHwnd(), &mousePt);

        // 调用JS函数更新视线
        // 限制调用频率或只在坐标变化较大时调用以优化性能
        static POINT lastSentMousePos = { -999, -999 };
        if (abs(mousePt.x - lastSentMousePos.x) > 2 || abs(mousePt.y - lastSentMousePos.y) > 2) {
            // 计算归一化坐标 (0.0 ~ 1.0)
            float normX = (float)mousePt.x / (float)winc->GetWide();
            float normY = (float)mousePt.y / (float)winc->GetTall();
            
            // 确保数值有效
            if(winc->GetWide() > 0 && winc->GetTall() > 0) {
                 std::wstring script = L"if(window.setFocus) window.setFocus(" + std::to_wstring(normX) + L", " + std::to_wstring(normY) + L");";
                 webview.ExecuteScript(script, nullptr);
                 lastSentMousePos = mousePt;
            }
        }

        // --- 绘制 Fast Response 切换按钮 --- (已移除)

        // --- 鼠标交互逻辑 (点击/长按) ---
        // 只有在未拖动且未点击按钮时触发
        if (!isDragging && !isHover) {
            static bool prevLeftDown = false;
            static std::chrono::steady_clock::time_point pressStartTime;
            static bool isLongPressHandled = false;
            
            // 获取左键状态 (高位为1表示按下)
            bool currentLeftDown = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;

            // 1. 按下瞬间
            if (currentLeftDown && !prevLeftDown) {
                pressStartTime = std::chrono::steady_clock::now();
                isLongPressHandled = false;
            }
            
            // 2. 按住期间 (检测长按)
            if (currentLeftDown && !isLongPressHandled) {
                auto now = std::chrono::steady_clock::now();
                auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(now - pressStartTime).count();
                
                // 长按阈值 800ms
                if (duration > 800) {
                    float normX = (float)mousePt.x / (float)winc->GetWide();
                    float normY = (float)mousePt.y / (float)winc->GetTall();
                    
                    std::wstring script = L"if(window.onInteract) window.onInteract('longpress', " + std::to_wstring(normX) + L", " + std::to_wstring(normY) + L");";
                    webview.ExecuteScript(script, nullptr);
                    
                    isLongPressHandled = true; // 避免重复触发
                }
            }

            // 3. 松开瞬间 (如果是短按则触发 tap)
            if (!currentLeftDown && prevLeftDown) {
                if (!isLongPressHandled) {
                    float normX = (float)mousePt.x / (float)winc->GetWide();
                    float normY = (float)mousePt.y / (float)winc->GetTall();
                    
                    std::wstring script = L"if(window.onInteract) window.onInteract('tap', " + std::to_wstring(normX) + L", " + std::to_wstring(normY) + L");";
                    webview.ExecuteScript(script, nullptr);
                }
            }

            prevLeftDown = currentLeftDown;
        }

        // 检查是否有待发送的 AI 回复
        std::string responseToSend;
        {
            std::lock_guard<std::mutex> lock(g_ResponseMutex);
            if (!g_PendingAIResponse.empty()) {
                responseToSend = g_PendingAIResponse;
                g_PendingAIResponse.clear();
            }
        }

        if (!responseToSend.empty()) {
            std::wstring wResponse = ai_client::encoding_utils::utf8_to_utf16(responseToSend);
            
            // 简单的转义处理，使用反引号包裹字符串
            std::wstring escapedResponse;
            for (wchar_t c : wResponse) {
                if (c == L'\\') escapedResponse += L"\\\\";
                else if (c == L'`') escapedResponse += L"\\`";
                else if (c == L'$') escapedResponse += L"\\$";
                else escapedResponse += c;
            }
            
            std::wstring script = L"if(window.setAIResponse) window.setAIResponse(`" + escapedResponse + L"`);";
            webview.ExecuteScript(script);
        }

		rnd->EndFrame(); //结束渲染帧
        Sleep(15); // 降低 CPU 占用，约 60 FPS
		// winc->SetPosition(screenwidth - winc->GetWide(), screenheight - winc->GetTall()); // 这一行会强制重置位置，必须注释掉！
	});

    // 允许跨域访问，否则无法加载 CDN 上的 Live2D 模型
	webview.SetInitializedCallback([&]() {
        // 设置透明背景，配合 CSS 实现透视效果
        webview.SetTransparentBackground(true);
		webview.LoadUrl(L"https://appassets/index.html"); //加载指定
		webview.EnableVirtualMouse(true);
	});

    //设置关闭回调
    winc->SetCloseCallback([&]()->bool{
        Sleep(2000);
        Flag2 = false; //关闭输入框
        Flag3 = false; //关闭对话泡
        return true;
    });

    //创建线程
    std::thread W1(Winc2);
    W1.detach();//脱离线程

	winc->CenterOnScreen(); //窗口居中
	winc->Show(); //显示窗口

    // 隐藏控制台窗口
    ShowWindow(GetConsoleWindow(), SW_HIDE);

	return winc->Run();
}

//2号窗口
int Winc2() {
	std::unique_ptr<Otter::OtterWindow>winc = std::make_unique<Otter::OtterWindow>(350, 50, L"inpput", L"OtterInput", Otter::ALWAYS_ON_TOP|Otter::LAYERED|Otter::BORDERLESS);
	if (!winc->Create())return -1; //创建窗口
    winc->EnableFlagCheck(true, &Flag2); //设置标志位
    winc->EnableBorderlessGlass(); //使用合成透明
    winc->EnableMousePenetration(false); // 禁止鼠标穿透，确保能够捕获输入
    std::unique_ptr<Otter::Graphics2D::Renderer>rnd = std::make_unique<Otter::Graphics2D::Renderer>(); //创建渲染器
    if (!rnd->Initialize(winc.get()))return -1; //初始化渲染器

    RECT rect{0,0,winc->GetWide(),winc->GetTall()};
    OtterWeb::OtterWebView2Renderer webview(winc->GetHwnd(), rect, rnd.get()); //创建web渲染器

    webview.SetInitializedCallback([&]() { //web初始化回调
        webview.LoadUrl(L"https://appassets/Input.html");
    });

    //接收消息
    webview.RegisterDataReceiver([&](std::wstring Data) {
        // Anti-duplicate (1s debounce)
        static std::string lastInput;
        static auto lastTime = std::chrono::steady_clock::now();
        std::string utf8Data = ai_client::encoding_utils::utf16_to_utf8(Data);
        auto now = std::chrono::steady_clock::now();
        if (utf8Data == lastInput && std::chrono::duration_cast<std::chrono::milliseconds>(now - lastTime).count() < 1000) {
            return; 
        }
        lastInput = utf8Data;
        lastTime = now;

        std::cout << "Received from Input: " << utf8Data << std::endl;

        // --- 重置闲置计时器 ---
        {
            std::lock_guard<std::mutex> lock(g_InteractionMutex);
            g_LastInteractionTime = std::chrono::steady_clock::now();
            g_IdleGreeted = false; // 允许下一次闲置问候
        }

        // 将消息传递给 GlobalAgent 处理
        if (GlobalAgent) {
             std::cout << "\n[WINC2 INPUT]: " << utf8Data << std::endl;
             
             // Handle Commands immediately
             if (utf8Data == "LOOK" || utf8Data == "LOOKSON" || utf8Data == "CLEAR" || utf8Data == "CONTEXT") {
                 std::string response = GlobalAgent->Chat(utf8Data);
                 if(!response.empty()) {
                     std::cout << "[MYSELF]: " << response << std::endl;
                     
                     std::lock_guard<std::mutex> lock(g_ResponseMutex);
                     g_PendingAIResponse = response;
                 }
             } else {
                 // Queue user message, let ConsoleLoop process it to avoid blocking and duplication
                 GlobalAgent->AddEvent("[USER]: " + utf8Data);
             }
        } else {
            std::cerr << "GlobalAgent is not initialized!" << std::endl;
        }
     });
    
    // 设置2号窗口位置跟随主窗口
    // 使用UpdateCallback或DrawCallback来实现跟随
    winc->SetDrawCallback([&](HDC hdc) {
        if (!rnd->BeginFrame())return;
        rnd->Clear(D2D1::ColorF(0, 0, 0, 0));
        rnd->EndFrame();
        
        // --- 强制激活窗口逻辑 ---
        // 检测鼠标是否在窗口范围内且按下了左键
        // 解决点击输入框但焦点仍被其他应用捕获的问题
        POINT cursorPos;
        GetCursorPos(&cursorPos);
        RECT winRect;
        GetWindowRect(winc->GetHwnd(), &winRect);

        // 如果鼠标在窗口内
        if (cursorPos.x >= winRect.left && cursorPos.x <= winRect.right &&
            cursorPos.y >= winRect.top && cursorPos.y <= winRect.bottom) {
            
            // 如果按下了左键
            if ((GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0) {
                HWND hForeground = GetForegroundWindow();
                // 只有当前台窗口既不是自己也不是主窗口时才抢夺焦点
                // 或者更激进点：只要不是自己就抢
                if (hForeground != winc->GetHwnd()) {
                    // 尝试将自己设为前台窗口
                    // AttachThreadInput 可能需要用于极其顽固的情况，但通常 SetForegroundWindow 足够
                    SetForegroundWindow(winc->GetHwnd());
                    SetFocus(winc->GetHwnd());
                }
            }
        }
        
        // 实时跟随主窗口位置
        // 将输入窗口放置在主窗口的正下方，水平居中
        int targetX = MainPox.x + (MainWinWith - winc->GetWide()) *1;
        int targetY = MainPox.y + MainWinTall;
        
        // 简单的平滑或直接设置
        winc->SetPosition(targetX, targetY);
    });

	winc->Show(); //显示窗口

    //主窗口高图层

	return winc->Run(); //开始运行
};