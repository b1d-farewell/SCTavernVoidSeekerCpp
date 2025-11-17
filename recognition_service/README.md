# 星际酒馆识别服务

## 功能说明

这是一个基于 Flask 的 HTTP 服务,提供图像识别功能:

1. **星际酒馆模式检测** - 检测是否进入星际酒馆对战模式
2. **卡牌名称识别** - 识别进场卡牌的名称  
3. **隐刀数量检测** - 检测获得的精英隐刀数量

## 安装

```bash
# 安装依赖
pip install -r requirements.txt
```

## 运行

```bash
# 启动服务
python app.py
```

服务将在 `http://localhost:5000` 启动

## API 接口

### 1. 健康检查

```
GET /ping
```

**响应:**
```json
{
  "success": true,
  "message": "Recognition service is running",
  "version": "1.0.0"
}
```

### 2. 图像识别

```
POST /recognize
Content-Type: application/json
```

**请求体:**
```json
{
  "image": "base64_encoded_image_data",
  "mode": "tavern_detect"  // 或 "card_name" 或 "shadow_count"
}
```

**响应示例 (星际酒馆检测):**
```json
{
  "success": true,
  "is_tavern": true,
  "confidence": 0.95,
  "mode": "tavern_detect"
}
```

**响应示例 (卡牌识别):**
```json
{
  "success": true,
  "result": "折跃援军",
  "confidence": 0.88,
  "mode": "card_name"
}
```

**响应示例 (隐刀检测):**
```json
{
  "success": true,
  "shadow_count": 3,
  "confidence": 0.92,
  "mode": "shadow_count"
}
```

## 开发说明

### 添加识别模型

1. 在 `TavernRecognizer` 类中实现具体的识别逻辑
2. 可以使用:
   - OpenCV 模板匹配
   - OCR (Tesseract)
   - 深度学习模型 (PyTorch/TensorFlow)

### 准备训练数据

在 `templates/` 目录下放置:
- 星际酒馆特征图像
- 卡牌名称模板
- 精英单位图标

## 测试

```python
import requests
import base64

# 读取测试图像
with open('test_image.png', 'rb') as f:
    img_data = base64.b64encode(f.read()).decode('utf-8')

# 发送识别请求
response = requests.post('http://localhost:5000/recognize', json={
    'image': img_data,
    'mode': 'tavern_detect'
})

print(response.json())
```

