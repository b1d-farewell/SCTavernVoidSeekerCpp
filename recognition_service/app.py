#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
星际酒馆猜牌助手 - 图像识别服务
使用 Flask 提供 HTTP API 接口
"""

from flask import Flask, request, jsonify, send_from_directory
import cv2
import numpy as np
import base64
from io import BytesIO
from PIL import Image
import os

# 尝试导入新的场景状态检测器，如果不存在则使用旧的
try:
    from scene_state_detector import SceneStateDetector
    USE_NEW_DETECTOR = True
    print("使用新的场景+状态检测器")
except ImportError:
    from scenario_detector import ScenarioDetector
    USE_NEW_DETECTOR = False
    print("使用旧的场景检测器")

app = Flask(__name__)

# 配置：增加请求大小限制以支持大尺寸截图（2560x1440约20MB Base64编码后）
app.config['MAX_CONTENT_LENGTH'] = 100 * 1024 * 1024  # 100MB max

class TavernRecognizer:
    """星际酒馆模式识别器"""
    
    def __init__(self):
        # 初始化场景检测器（新版或旧版）
        if USE_NEW_DETECTOR:
            self.detector = SceneStateDetector()
            print("✓ 场景+状态检测器初始化完成")
        else:
            self.detector = ScenarioDetector()
            print("✓ 场景检测器初始化完成")
        
    def detect_scene(self, image, scene_name):
        """
        检测指定场景和状态（新API）
        :param image: OpenCV图像 (BGR格式)
        :param scene_name: 场景名称 (e.g., "hero_selection", "tavern_prepare")
        :return: dict 包含 scene, scene_matched, state, state_matched, confidence 等字段
        """
        if USE_NEW_DETECTOR:
            result = self.detector.detect_scene(image, scene_name)
            states_str = ', '.join(result.get('states', [])) if result.get('states') else 'N/A'
            print(f"场景检测({scene_name}): scene_matched={result['scene_matched']}, " +
                  f"states=[{states_str}], state_matched={result.get('state_matched', False)}, " +
                  f"confidence={result['confidence']:.3f}")
        else:
            # 使用旧检测器的兼容模式
            result = self.detector.detect(image, scene_name)
            # 转换为新格式
            result = {
                'scene': scene_name,
                'scene_matched': result.get('matched', False),
                'state': '',
                'state_matched': False,
                'confidence': result.get('confidence', 0.0),
                'details': result.get('details', {})
            }
            print(f"场景检测({scene_name}): scene_matched={result['scene_matched']}, " +
                  f"confidence={result['confidence']:.3f}")
        
        return result
    
    def detect_scenario(self, image, scenario_id="tavern_any"):
        """
        检测指定场景（旧API，保持兼容）
        :param image: OpenCV图像 (BGR格式)
        :param scenario_id: 场景ID
        :return: dict 检测结果
        """
        if USE_NEW_DETECTOR:
            # 新检测器使用 detect_scene
            return self.detect_scene(image, scenario_id)
        else:
            result = self.detector.detect(image, scenario_id)
            print(f"场景检测({scenario_id}): matched={result['matched']}, " +
                  f"confidence={result['confidence']:.3f}")
            return result
    
    def recognize_card_name(self, image):
        """
        识别卡牌名称
        :param image: OpenCV图像
        :return: (card_name, confidence)
        """
        # TODO: 使用OCR或模板匹配识别卡牌名称
        return "", 0.0
    
    def detect_shadow_count(self, image):
        """
        检测精英隐刀数量
        :param image: OpenCV图像
        :return: (shadow_count, confidence)
        """
        # TODO: 识别精英单位图标并计数
        return 0, 0.0

# 全局识别器实例
recognizer = TavernRecognizer()

def decode_image(image_data, width=None, height=None):
    """
    解码Base64图像数据
    :param image_data: Base64编码的图像字符串或原始像素数据
    :param width: 图像宽度（如果是原始像素数据）
    :param height: 图像高度（如果是原始像素数据）
    :return: OpenCV图像 (BGR格式)
    """
    try:
        # 解码Base64
        img_bytes = base64.b64decode(image_data)
        
        # 如果提供了宽高，说明是原始像素数据
        if width and height:
            # 将字节数据转换为numpy数组
            pixels = np.frombuffer(img_bytes, dtype=np.uint8)
            
            print(f"[DEBUG] 解码原始像素数据: width={width}, height={height}, 接收字节数={len(img_bytes)}, 像素数组长度={len(pixels)}")
            
            # 确保数据大小匹配
            expected_size = width * height * 4  # 32位 = 4 bytes per pixel
            print(f"[DEBUG] 期望像素数据大小: {expected_size}")
            
            if len(pixels) < expected_size:
                print(f"[ERROR] 像素数据不足: 期望 {expected_size}, 实际 {len(pixels)}, 缺少 {expected_size - len(pixels)} 字节")
                # 尝试使用实际数据大小，可能图像被截断了
                actual_pixels = len(pixels) // 4
                actual_height = actual_pixels // width
                print(f"[DEBUG] 尝试使用实际数据: 实际像素数={actual_pixels}, 实际高度={actual_height}")
                if actual_height > 0:
                    actual_size = width * actual_height * 4
                    image = pixels[:actual_size].reshape((actual_height, width, 4))
                    cv_image = image[:, :, :3].copy()
                    print(f"[WARNING] 使用截断的图像: {actual_height}x{width} (原始: {height}x{width})")
                    return cv_image
                return None
            
            if len(pixels) > expected_size:
                print(f"[WARNING] 像素数据超出: 期望 {expected_size}, 实际 {len(pixels)}, 多余 {len(pixels) - expected_size} 字节")
                # 只使用期望的大小
                pixels = pixels[:expected_size]
            
            # 重塑为图像 (height, width, 4)
            # Windows GetDIBits 返回的是 BGRA 格式（Blue, Green, Red, Alpha）
            try:
                image = pixels.reshape((height, width, 4))
                print(f"[DEBUG] 成功重塑图像: shape={image.shape}")
            except ValueError as e:
                print(f"[ERROR] 重塑图像失败: {e}")
                print(f"[DEBUG] pixels长度={len(pixels)}, 需要={height * width * 4}")
                return None
            
            # Windows位图是BGRA格式，需要转换为BGR
            # 方法1：直接使用BGR通道（忽略Alpha）
            cv_image = image[:, :, :3].copy()  # 取前3个通道（BGR），忽略Alpha
            print(f"[DEBUG] 最终图像尺寸: {cv_image.shape}")
            
            return cv_image
        else:
            # 尝试作为PNG/JPEG图像解码
            pil_image = Image.open(BytesIO(img_bytes))
            # 转换为OpenCV格式
            cv_image = cv2.cvtColor(np.array(pil_image), cv2.COLOR_RGB2BGR)
            return cv_image
    except Exception as e:
        print(f"图像解码错误: {e}")
        import traceback
        traceback.print_exc()
        return None

@app.route('/')
def index():
    """调试界面首页"""
    return send_from_directory('templates', 'debug.html')

@app.route('/ping', methods=['GET'])
def ping():
    """健康检查端点"""
    return jsonify({
        'success': True,
        'message': 'Recognition service is running',
        'version': '1.0.0'
    })

@app.route('/recognize', methods=['POST'])
def recognize():
    """
    主识别端点
    请求格式:
    {
        "image": "base64_encoded_image",
        "width": int (optional, for raw pixel data),
        "height": int (optional, for raw pixel data),
        "scenario": "tavern_any" | "tavern_prepare" | "tavern_battle" | "card_name" | "shadow_count"
    }
    
    返回格式:
    {
        "success": true,
        "matched": bool,           // 是否匹配（对于场景检测）
        "confidence": float,       // 总体置信度
        "scenario": str,           // 场景/模式标识
        "details": {...},          // 详细信息
        "extra_data": {...}        // 额外数据
    }
    """
    try:
        data = request.get_json()
        
        if not data or 'image' not in data:
            return jsonify({
                'success': False,
                'error': 'Missing required field: image'
            }), 400
        
        # 解码图像
        width = data.get('width')
        height = data.get('height')
        image = decode_image(data['image'], width, height)
        if image is None:
            return jsonify({
                'success': False,
                'error': 'Failed to decode image'
            }), 400
        
        scenario = data.get('scenario', 'tavern_any')
        
        # 调试：保存接收到的图像（可选，用于检查图像质量）
        import os
        debug_image_dir = "debug_received_images"
        if not os.path.exists(debug_image_dir):
            os.makedirs(debug_image_dir)
        
        import time
        timestamp = int(time.time())
        debug_filename = os.path.join(debug_image_dir, f"received_{timestamp}_{scenario}.png")
        
        # 保存图像
        success = cv2.imwrite(debug_filename, image)
        if success:
            print(f"[DEBUG] 已保存接收到的图像: {debug_filename}")
            print(f"  请求尺寸: {width}x{height}")
            print(f"  实际图像尺寸: {image.shape}")
            print(f"  图像数据类型: {image.dtype}")
            
            # 检查图像是否完整
            if image.shape[0] != height or image.shape[1] != width:
                print(f"  [WARNING] 图像尺寸不匹配！请求: {width}x{height}, 实际: {image.shape[1]}x{image.shape[0]}")
        else:
            print(f"[ERROR] 保存图像失败: {debug_filename}")
        
        # 根据场景执行识别
        if scenario in ['tavern_any', 'tavern_prepare', 'tavern_battle', 'hero_selection']:
            # 场景和状态检测（新API）
            if USE_NEW_DETECTOR:
                result = recognizer.detect_scene(image, scenario)
                
                # 调试输出
                print(f"[DEBUG] detect_scene 返回结果:")
                print(f"  scene: {result.get('scene')}")
                print(f"  scene_matched: {result.get('scene_matched')}")
                print(f"  states: {result.get('states', [])}")
                print(f"  state_matched: {result.get('state_matched')}")
                print(f"  confidence: {result.get('confidence')}")
                
                return jsonify({
                    'success': True,
                    'scene': result['scene'],
                    'scene_matched': result['scene_matched'],
                    'states': result.get('states', []),  # 状态列表
                    'state_matched': result.get('state_matched', False),
                    'confidence': result['confidence'],
                    'details': result.get('details', {}),
                    'extra_data': result.get('extra_data', {}),
                    # 向后兼容旧字段
                    'matched': result['scene_matched'],
                    'scenario': result['scene'],
                    'state': result.get('states', [''])[0] if result.get('states') else ''  # 取第一个状态兼容旧API
                })
            else:
                # 旧API兼容
                result = recognizer.detect_scenario(image, scenario)
                return jsonify({
                    'success': True,
                    'matched': result['matched'],
                    'confidence': result['confidence'],
                    'scenario': result['scenario'],
                    'details': result['details'],
                    'extra_data': result.get('extra_data', {}),
                    # 新字段（空值）
                    'scene': result['scenario'],
                    'scene_matched': result['matched'],
                    'state': '',
                    'state_matched': False
                })
        
        elif scenario == 'card_name':
            card_name, confidence = recognizer.recognize_card_name(image)
            return jsonify({
                'success': True,
                'matched': len(card_name) > 0,
                'result': card_name,
                'confidence': float(confidence),
                'scenario': scenario
            })
        
        elif scenario == 'shadow_count':
            shadow_count, confidence = recognizer.detect_shadow_count(image)
            return jsonify({
                'success': True,
                'matched': shadow_count > 0,
                'shadow_count': int(shadow_count),
                'confidence': float(confidence),
                'scenario': scenario
            })
        
        else:
            return jsonify({
                'success': False,
                'error': f'Unknown scenario: {scenario}'
            }), 400
    
    except Exception as e:
        import traceback
        traceback.print_exc()
        return jsonify({
            'success': False,
            'error': str(e)
        }), 500

@app.route('/train', methods=['POST'])
def train():
    """
    训练/添加模板端点
    用于添加新的卡牌模板或星际酒馆特征模板
    """
    # TODO: 实现模板训练功能
    return jsonify({
        'success': True,
        'message': 'Training endpoint not implemented yet'
    })

if __name__ == '__main__':
    print("=" * 60)
    print("🎮 星际酒馆识别服务启动中...")
    print("=" * 60)
    print(f"服务地址: http://localhost:5000")
    print(f"")
    print(f"📱 调试界面: http://localhost:5000")
    print(f"   在浏览器中打开，可视化测试识别效果")
    print(f"")
    print(f"🔌 API端点:")
    print(f"   GET  /ping       - 健康检查")
    print(f"   POST /recognize  - 图像识别")
    print(f"   POST /train      - 模板训练（未实现）")
    print("=" * 60)
    print("")
    
    app.run(host='0.0.0.0', port=5000, debug=True)

