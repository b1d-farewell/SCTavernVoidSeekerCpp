# 星际酒馆猜牌助手 - 使用指南

## 🚀 快速开始

### 第一步: 编译 C++ 程序

```bash
# 1. 确保已安装依赖
# - Visual Studio 2019/2022
# - CMake 3.15+
# - nlohmann/json (已包含在 3rdparty/)
# - ImGui (需要克隆)

# 2. 克隆 ImGui
git clone https://github.com/ocornut/imgui.git

# 3. 编译
mkdir build
cd build
cmake ..
cmake --build . --config Release

# 4. 程序位于
build/bin/Release/TavernZeratoGuess.exe
```

### 第二步: 启动识别服务

```bash
# 进入服务目录
cd recognition_service

# 启动服务 (Windows)
start.bat

# 或手动启动 (所有平台)
pip install -r requirements.txt
python app.py
```

服务将在 `http://localhost:5000` 运行

### 第三步: 制作模板图像

参考 `recognition_service/TEMPLATES_GUIDE.md` 制作模板:

1. 启动星际争霸 II
2. 进入星际酒馆模式
3. 截取特征元素 (按钮、标题、图标等)
4. 保存到 `recognition_service/templates/tavern/`
5. 重启识别服务

### 第四步: 运行主程序

1. 双击 `build/bin/Release/TavernZeratoGuess.exe`
2. 程序界面将显示

## 📖 功能说明

### 1. 游戏检测

程序会自动检测 `SC2_x64.exe` 进程:
- **⚪ 未检测到游戏** - 等待游戏启动
- **🟢 检测到星际争霸 II** - 游戏正在运行

### 2. 酒馆模式检测

两种方式进入酒馆模式:

#### 方式A: 手动标记 (推荐初次使用)
1. 在游戏中进入星际酒馆
2. 点击"手动标记 - 已进入酒馆"按钮
3. 状态变为 🟢 已进入星际酒馆

#### 方式B: 自动检测
1. 勾选"启用自动检测"
2. 确保识别服务在线 (显示 ✓ 识别服务在线)
3. 点击"立即检测"或等待自动检测
4. 如果识别成功,自动进入酒馆模式

### 3. 手动记牌

进入酒馆模式后:

1. **选择牌组**: 勾选要使用的扩展包
2. **记录进场卡牌**:
   - 选择种族
   - 选择等级
   - 点击卡牌
   - 选择是否获得隐刀
   - 点击"进场!"

3. **查看推理结果**:
   - 下方显示所有可能的预言牌
   - 按种族/单位数/价值排序

4. **管理记录**:
   - 查看进场记录表
   - 点击"移除"删除错误记录
   - 点击"清除全部记录"重新开始

## 🎯 识别服务说明

### 服务状态

- ✓ 识别服务在线 - 正常
- ✗ 识别服务离线 - 服务未启动或端口被占用

### 调试功能

启用自动检测后,每次检测会:
1. 保存截图到 `tavern_detect.png`
2. 在服务控制台显示匹配结果
3. 在程序中显示置信度

### 模板管理

模板存储位置:
```
recognition_service/
└── templates/
    └── tavern/
        ├── tavern_button.png
        ├── tavern_title.png
        ├── tavern_icon.png
        └── ...
```

更新模板:
1. 替换或添加图像文件
2. 重启识别服务
3. 新模板自动加载

## ⚙️ 配置

### C++ 端配置

编辑 `src/overlay_window.cpp`:

```cpp
// 识别服务地址
recognitionClient_.SetServiceUrl("http://localhost:5000");

// 截图区域 (全屏)
recognitionRegion_ = CaptureRegion(0, 0, 1920, 1080);
```

### Python 端配置

编辑 `recognition_service/tavern_detector.py`:

```python
# 匹配阈值 (0.5-0.9)
threshold = 0.7  # 单个模板阈值

# 需要匹配的模板比例
match_ratio >= 0.5  # 至少匹配 50%
```

## 🐛 故障排查

### 问题 1: 未检测到游戏

**原因**: 进程名或窗口标题不匹配
**解决**: 
- 确保游戏进程为 `SC2_x64.exe`
- 确保窗口标题包含"星际争霸"或"StarCraft"

### 问题 2: 识别服务离线

**原因**: 服务未启动或端口冲突
**解决**:
- 运行 `recognition_service/start.bat`
- 检查 5000 端口是否被占用
- 查看服务控制台错误信息

### 问题 3: 识别率低

**原因**: 模板质量不好或数量不足
**解决**:
- 参考 `TEMPLATES_GUIDE.md` 制作更好的模板
- 增加模板数量到 5-7 个
- 使用更清晰、更独特的特征

### 问题 4: 误识别

**原因**: 模板特征不够独特
**解决**:
- 选择只在酒馆模式出现的元素
- 避免通用 UI 元素
- 提高匹配阈值

### 问题 5: 卡牌数为 0

**原因**: 数据文件未正确复制
**解决**:
- 重新编译项目
- 检查 `build/bin/Release/data/` 目录
- 确保 JSON 文件存在

## 📊 性能优化

### 降低CPU占用

自动检测会持续占用 CPU,建议:
1. 只在需要时开启自动检测
2. 检测成功后关闭自动检测
3. 使用手动标记模式

### 提高识别速度

1. 减少模板数量 (5-7个即可)
2. 缩小模板尺寸 (100-300px)
3. 使用更快的匹配算法

## 🔄 游戏版本更新

当星际争霸 II 更新后:

1. **检查**: 启动游戏查看酒馆界面变化
2. **测试**: 使用现有模板测试识别
3. **更新**: 重新截取变化的元素
4. **替换**: 更新模板文件
5. **验证**: 测试新模板效果

## 📝 数据备份

重要文件:
- `build/bin/Release/data/` - 卡牌数据
- `recognition_service/templates/` - 识别模板

建议定期备份这些目录。

## 🎓 进阶功能

### 自定义卡牌数据

可以编辑 `data/*.json` 添加自定义卡牌:

```json
{
  "name": "自定义扩展包",
  "cards": [
    {
      "id": "自定义卡牌",
      "race": "Protess",
      "level": 1,
      "number": 5,
      "value": 600
    }
  ]
}
```

### 热键支持 (计划中)

- F9: 快速截图识别
- F10: 手动标记酒馆
- F11: 清除记录

## 📞 反馈与支持

遇到问题?
1. 查看日志输出
2. 检查 `tavern_detect.png` 截图
3. 查看服务控制台
4. 提交 Issue

## 📄 许可证

MIT License - 详见 LICENSE 文件

