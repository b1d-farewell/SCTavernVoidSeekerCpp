# 场景检测配置指南

## 概述

`config.json` 文件用于配置各种场景的检测规则。Python服务根据此配置进行模板匹配和决策判断，C++客户端只需要根据返回的 `matched` 字段判断是否匹配成功。

## 配置文件结构

```json
{
  "scenarios": {
    "场景ID": {
      "description": "场景描述",
      "mode_name": "场景标识",
      "enabled": true/false,
      "templates": [...],
      "decision_rules": {...}
    }
  },
  "matching_params": {...}
}
```

## 场景配置

### 场景ID

- `tavern_any`: 星际酒馆局内-任意阶段
- `tavern_prepare`: 星际酒馆局内-准备阶段（未来支持）
- `tavern_battle`: 星际酒馆局内-战斗阶段（未来支持）

### 模板配置

每个场景可以配置多个模板：

```json
{
  "name": "模板名称",
  "file": "templates/tavern/template.png",
  "weight": 0.4,
  "min_confidence": 0.65,
  "required": false,
  "description": "模板说明"
}
```

- `name`: 模板唯一标识
- `file`: 模板图片文件路径（相对于config.json）
- `weight`: 权重（用于加权评分，0.0-1.0）
- `min_confidence`: 最小置信度阈值（0.0-1.0）
- `required`: 是否必须匹配（暂未使用）
- `description`: 说明文字

### 决策规则

决策规则决定了如何综合判断多个模板的匹配结果：

```json
"decision_rules": {
  "min_weighted_score": 0.5,
  "fallback_groups": [...]
}
```

#### 主规则：加权评分

```json
"min_weighted_score": 0.5
```

计算方式：
- 对于每个**匹配成功**的模板（confidence >= min_confidence）
- 计算加权分数：`weighted_score = Σ(confidence * weight) / Σ(weight)`
- 如果 `weighted_score >= min_weighted_score`，则判定为匹配

#### 后备规则组

当主规则不满足时，检查后备规则：

**规则类型1：最小匹配数量**

```json
{
  "description": "至少2个模板匹配",
  "min_matches": 2,
  "min_avg_confidence": 0.6
}
```

- 至少有 `min_matches` 个模板匹配成功
- 且这些模板的平均置信度 >= `min_avg_confidence`

**规则类型2：指定模板必须匹配**

```json
{
  "description": "base-pack单独高置信度匹配",
  "required_templates": ["base-pack"],
  "min_confidence": 0.75
}
```

- `required_templates` 列表中的所有模板都必须达到 `min_confidence`

## 使用建议

### 1. 调整模板权重

- 重要的、稳定的特征（如固定UI元素）：设置较高权重（0.3-0.5）
- 次要的、可能变化的特征：设置较低权重（0.1-0.2）

### 2. 调整置信度阈值

- 如果误检（不在酒馆却判定为酒馆）：提高 `min_confidence` 和 `min_weighted_score`
- 如果漏检（在酒馆却未检测到）：降低阈值

### 3. 使用后备规则

- 主规则应该严格（高阈值），确保准确性
- 后备规则可以宽松一些，避免漏检

### 4. 模板选择

- 选择游戏中**固定不变**的UI元素
- 避免选择会变化的文字、数字
- 同时选择多个不同位置的特征，提高鲁棒性

## 示例场景

### 当前配置（tavern_any）

```
匹配逻辑：
1. 主规则：加权分数 >= 0.5
   - base-pack(40%) + tavern-logo(30%) + void-seeker-title(20%) + card-back(10%)
   
2. 后备规则1：至少2个模板匹配，平均置信度 >= 0.6

3. 后备规则2：base-pack 单独匹配，置信度 >= 0.75
```

这个配置的含义：
- **理想情况**：多个特征都匹配到，加权分数高
- **一般情况**：至少2个特征匹配到
- **最低要求**：核心特征（base-pack）高置信度匹配

## API接口

### 请求格式

```json
POST /recognize
{
  "image": "base64_encoded_pixels",
  "width": 1920,
  "height": 1080,
  "scenario": "tavern_any"
}
```

### 返回格式

```json
{
  "success": true,
  "matched": true,              // 是否匹配（C++只需要看这个字段）
  "confidence": 0.73,           // 总体置信度
  "scenario": "tavern_any",     // 场景标识
  "details": {                  // 各模板详细匹配结果（调试用）
    "base-pack": {
      "confidence": 0.82,
      "matched": true,
      "position": [100, 200],
      "weight": 0.4
    },
    ...
  },
  "extra_data": {}              // 额外数据（未来可能用于其他场景）
}
```

## 热更新

修改 `config.json` 后，重启Python服务即可生效。未来可以添加 `/reload` 端点支持热更新。

## 调试

1. 查看Python服务的控制台输出，会显示每个模板的匹配度
2. 使用 `/recognize` 端点的 `details` 字段查看详细匹配结果
3. 调整阈值后测试，直到达到理想的检测效果

