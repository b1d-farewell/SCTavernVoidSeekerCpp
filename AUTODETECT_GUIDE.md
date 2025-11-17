# 星际酒馆自动识别功能开发指南

## 📋 当前进度

### ✅ 已完成

1. **游戏进程检测模块** (`game_detector.h/cpp`)
   - 检测 SC2_x64.exe 进程
   - 查找游戏主窗口
   - 状态机管理 (未检测/已检测游戏/已进入酒馆/记牌中)

2. **屏幕截图模块** (`screen_capture.h/cpp`)
   - 全屏截图
   - 指定区域截图
   - 窗口截图
   - PNG保存功能

3. **图像识别客户端** (`recognition_client.h/cpp`)
   - HTTP 通信框架
   - JSON 请求/响应解析
   - 三种识别模式接口

4. **Python 识别服务** (`recognition_service/`)
   - Flask HTTP 服务
   - 三个识别端点 (星际酒馆检测/卡牌识别/隐刀检测)
   - 健康检查接口

### 🚧 下一步工作

1. **完善 overlay_window.cpp**
   - 添加 `RenderGameDetectionPanel()` 实现
   - 显示游戏检测状态
   - 手动/自动切换酒馆模式按钮

2. **实现HTTP通信**
   - 完善 `recognition_client.cpp` 中的 `PostImage()` 方法
   - 使用 WinHTTP 发送图像数据
   - Base64 编码实现

3. **训练识别模型**
   - 收集星际酒馆特征图像
   - 实现模板匹配算法
   - 或训练深度学习模型

## 🎯 使用流程

### 第一阶段: 检测游戏

```
[未检测] -> 自动检测SC2_x64.exe -> [游戏已检测]
```

用户看到: 
- ⚪ 未检测到游戏
- 🟢 检测到星际争霸 II (进程ID: 12345)

### 第二阶段: 检测酒馆模式

```
[游戏已检测] -> 手动标记/自动检测 -> [酒馆模式]
```

**手动模式**:
- 用户点击"进入酒馆模式"按钮
- 立即切换状态

**自动模式**:
- 启用自动检测
- 每秒截图识别
- Python服务返回是否为酒馆模式
- 置信度 > 0.85 则切换状态

### 第三阶段: 自动记牌

```
[酒馆模式] -> 监控卡牌进场 -> 自动识别并记录
```

- 监控特定区域
- 检测卡牌名称
- 检测隐刀数量
- 自动添加到记录

## 🔧 配置示例

### C++ 端配置

```cpp
// 游戏检测
gameDetector_.DetectGameProcess();

// 识别服务配置
recognitionClient_.SetServiceUrl("http://localhost:5000");

// 截图区域配置
recognitionRegion_ = CaptureRegion(100, 100, 800, 600);
```

### Python 服务配置

```python
# 启动服务
python recognition_service/app.py

# 服务将运行在 http://localhost:5000
```

## 📡 API 接口

### 1. 检测星际酒馆模式

**请求:**
```http
POST /recognize HTTP/1.1
Content-Type: application/json

{
  "image": "base64_encoded_png_data",
  "mode": "tavern_detect"
}
```

**响应:**
```json
{
  "success": true,
  "is_tavern": true,
  "confidence": 0.92
}
```

### 2. 识别卡牌名称

**请求:**
```json
{
  "image": "base64_encoded_png_data",
  "mode": "card_name"
}
```

**响应:**
```json
{
  "success": true,
  "result": "折跃援军",
  "confidence": 0.88
}
```

### 3. 检测隐刀数量

**请求:**
```json
{
  "image": "base64_encoded_png_data",
  "mode": "shadow_count"
}
```

**响应:**
```json
{
  "success": true,
  "shadow_count": 3,
  "confidence": 0.95
}
```

## 🛠️ 开发任务

### TODO List

- [ ] 实现 WinHTTP POST 请求
- [ ] 实现 Base64 编码
- [ ] 实现 PNG 编码 (或使用 OpenCV)
- [ ] 添加游戏检测面板UI
- [ ] 实现自动检测循环
- [ ] 收集训练数据
- [ ] 训练识别模型
- [ ] 性能优化 (降低CPU占用)
- [ ] 添加配置文件保存
- [ ] 添加日志记录

## 📝 代码示例

### 游戏检测循环

```cpp
void OverlayWindow::Update() {
    // 每秒检测一次
    static auto lastCheck = std::chrono::steady_clock::now();
    auto now = std::chrono::steady_clock::now();
    
    if (now - lastCheck > std::chrono::seconds(1)) {
        lastCheck = now;
        
        // 检测游戏进程
        if (!gameDetector_.IsGameRunning()) {
            gameDetector_.DetectGameProcess();
        }
        
        // 自动检测酒馆模式
        if (autoDetectTavern_ && 
            gameDetector_.GetState() == GameState::GameDetected) {
            AutoDetectTavernMode();
        }
    }
}
```

### 自动检测酒馆

```cpp
void OverlayWindow::AutoDetectTavernMode() {
    // 截图
    ImageData screenshot = screenCapture_.CaptureRegion(recognitionRegion_);
    
    // 发送识别请求
    RecognitionResponse response = recognitionClient_.DetectTavernMode(screenshot);
    
    // 判断结果
    if (response.success && 
        response.isTavernMode && 
        response.confidence > 0.85f) {
        gameDetector_.MarkTavernMode();
        statusMessage_ = "已自动检测到星际酒馆模式!";
    }
}
```

## 📚 参考资料

- WinHTTP 文档: https://docs.microsoft.com/en-us/windows/win32/winhttp/
- OpenCV Python: https://docs.opencv.org/
- Flask 文档: https://flask.palletsprojects.com/
- nlohmann/json: https://github.com/nlohmann/json

## 🎮 测试步骤

1. 启动 Python 识别服务
2. 启动 C++ 主程序
3. 启动星际争霸 II
4. 检查游戏检测状态
5. 进入星际酒馆
6. 测试手动/自动模式切换
7. 测试卡牌识别功能

