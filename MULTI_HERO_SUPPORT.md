# 多英雄支持更新说明

## 概述

已完成对系统的全面更新，支持同时检测多个选定英雄。系统现在使用两层状态结构：
1. **场景（Scene）**: 游戏所处的阶段（如英雄选择、酒馆准备、酒馆战斗）
2. **状态（States）**: 该场景下的具体状态，主要是选定的英雄列表

## 核心改动

### 1. C++ 端更改

#### `src/game_detector.h`
- **`GameScene` 枚举**: 定义场景类型
  - `NotDetected`: 未检测到游戏
  - `GameDetected`: 检测到SC2但不在特定场景
  - `HeroSelection`: 英雄选择阶段
  - `TavernPrepare`: 酒馆准备阶段
  - `TavernBattle`: 酒馆战斗阶段

- **`GameState` 结构体**: 包含场景和英雄列表
  - `scene`: 当前场景
  - `selectedHeroes`: 选定的英雄列表（`std::vector<std::string>`）
  - `GetZeratulCount()`: 获取泽拉图的数量
  - `HasExactlyOneZeratul()`: 判断是否恰好有一个泽拉图
  - `CanUsePredictionTool()`: 判断是否可以使用猜牌工具
    - **条件**: 场景为 `TavernPrepare` 且恰好有一个泽拉图
  - `GetHeroesDisplayString()`: 获取英雄列表的显示字符串

- **`GameDetector` 类**:
  - `UpdateState(GameScene, vector<string>)`: 更新场景和英雄列表
  - `SetSelectedHeroes(vector<string>)`: 设置英雄列表

#### `src/recognition_client.h`
- **`RecognitionResponse` 结构体**:
  - `scene`: 场景名称
  - `states`: 状态列表（`std::vector<std::string>`）
  - `sceneMatched`: 场景是否匹配
  - `stateMatched`: 状态是否匹配（至少有一个状态）

#### `src/recognition_client.cpp`
- **`ParseResponse()`**: 解析JSON响应
  - 支持 `states` 数组字段（新格式）
  - 向后兼容单个 `state` 字段（旧格式）

#### `src/overlay_window.cpp`
- **自动检测逻辑**: 更新为使用新的状态结构
  - 从 `GameDetected` 检测进入特定场景
  - 在场景内检测英雄状态变化
  - 检测场景切换和离开

- **UI 显示**:
  - 显示当前场景和英雄列表
  - 根据泽拉图数量显示不同颜色：
    - 绿色：恰好1个泽拉图（工具可用）
    - 橙色：多个泽拉图（工具不可用）
    - 黄色：无泽拉图（工具不可用）
  - 显示详细的工具可用性提示

- **功能禁用**:
  - `RenderGuessPanel()`: 当工具不可用时禁用猜牌面板
  - `RenderHistoryTable()`: 当工具不可用时禁用历史记录
  - `RenderCandidatesPanel()`: 当工具不可用时禁用候选牌

### 2. Python 端更改

#### `recognition_service/scene_state_detector.py`
- **`detect_state()` 方法**: 支持检测多个英雄
  - 对每个英雄模板进行匹配
  - 返回所有置信度达标的英雄
  - 返回字段：
    - `state_values`: 英雄名称列表
    - `display_names`: 显示名称列表
    - `matched`: 是否至少检测到一个英雄
    - `confidence`: 平均置信度

- **`detect_scene()` 方法**: 主检测接口
  - 接受 `scene_name` 参数指定场景
  - 同时检测场景匹配和英雄状态
  - 返回格式：
    ```python
    {
        "scene": str,              # 场景名称
        "scene_matched": bool,     # 场景是否匹配
        "states": [str, ...],      # 英雄列表
        "state_matched": bool,     # 是否检测到英雄
        "confidence": float,       # 置信度
        "details": {...}           # 详细信息
    }
    ```

- **辅助方法**:
  - `_detect_specific_scene()`: 检测指定场景
  - `_detect_any_scene()`: 自动检测场景

#### `recognition_service/app.py`
- **兼容性处理**: 同时支持新旧检测器
  - 使用 `USE_NEW_DETECTOR` 标志判断
  - 新检测器返回 `states` 数组
  - 旧检测器兼容模式返回空的 `states`

- **JSON 响应格式**:
  ```json
  {
      "success": true,
      "scene": "tavern_prepare",
      "scene_matched": true,
      "states": ["zeratul", "artanis"],
      "state_matched": true,
      "confidence": 0.85,
      "details": {...},
      // 向后兼容字段
      "matched": true,
      "scenario": "tavern_prepare",
      "state": "zeratul"
  }
  ```

## 使用场景

### 猜牌工具激活条件

猜牌工具只有在满足以下**所有条件**时才会激活：
1. 当前场景为 **酒馆-准备阶段** (`TavernPrepare`)
2. 选定的英雄中 **恰好有一个泽拉图** (`GetZeratulCount() == 1`)

### 示例场景

#### ✅ 工具可用
- 场景：酒馆-准备阶段
- 英雄：`["zeratul"]`
- 状态：绿色 ✓ 显示 "猜牌工具已启用"

#### ❌ 工具不可用（多个泽拉图）
- 场景：酒馆-准备阶段
- 英雄：`["zeratul", "zeratul", "artanis"]`
- 状态：橙色 ⚠ 显示 "需要恰好选择1个泽拉图 (当前: 2个)"

#### ❌ 工具不可用（无泽拉图）
- 场景：酒馆-准备阶段
- 英雄：`["artanis", "raynor"]`
- 状态：黄色 ⚠ 显示 "需要恰好选择1个泽拉图 (当前: 0个)"

#### ❌ 工具不可用（错误场景）
- 场景：酒馆-战斗阶段
- 英雄：`["zeratul"]`
- 状态：灰色 ○ 显示 "猜牌工具未激活 (需要准备阶段 + 恰好1个泽拉图)"

## 配置要求

### Python 配置 (`recognition_service/config_v2.json`)

需要配置英雄识别模板，例如：

```json
{
  "states": {
    "selected_hero": {
      "description": "选定的英雄",
      "applicable_scenes": ["hero_selection", "tavern_prepare", "tavern_battle"],
      "heroes": [
        {
          "name": "zeratul",
          "display_name": "泽拉图",
          "templates": [
            {
              "path": "templates/heroes/zeratul_icon_1.png",
              "min_confidence": 0.7
            }
          ]
        },
        {
          "name": "artanis",
          "display_name": "阿塔尼斯",
          "templates": [
            {
              "path": "templates/heroes/artanis_icon_1.png",
              "min_confidence": 0.7
            }
          ]
        }
      ],
      "decision_rules": {
        "min_confidence": 0.7
      }
    }
  }
}
```

## 测试步骤

1. 启动 Python 识别服务
2. 启动 C++ 应用
3. 启用"自动检测酒馆模式"
4. 进入游戏：
   - 英雄选择阶段 → 检测选定的英雄
   - 进入酒馆准备阶段 → 检测场景和英雄状态
   - 只有恰好一个泽拉图时，猜牌工具才会启用

## 向后兼容性

所有更改都保持了向后兼容：
- C++ 端支持旧的单状态响应格式
- Python 端返回包含旧字段的响应
- 旧的场景检测器仍然可以工作（通过兼容模式）

## 未来扩展

系统现在支持多英雄检测，可以轻松扩展到其他英雄相关的功能：
- 为不同英雄提供不同的猜牌策略
- 支持多英雄协作的特殊规则
- 添加更多英雄特有的UI提示

