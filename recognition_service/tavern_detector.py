#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
星际酒馆模式检测器
基于模板匹配和特征点检测
"""

import cv2
import numpy as np
import os
from pathlib import Path

class TavernDetector:
    """星际酒馆模式检测器"""
    
    def __init__(self, templates_dir="templates/tavern"):
        """
        初始化检测器
        :param templates_dir: 模板图像目录
        """
        self.templates_dir = Path(templates_dir)
        self.templates = []
        self.load_templates()
        
    def load_templates(self):
        """加载所有模板图像"""
        self.templates = []
        
        if not self.templates_dir.exists():
            print(f"警告: 模板目录不存在: {self.templates_dir}")
            self.templates_dir.mkdir(parents=True, exist_ok=True)
            self._create_placeholder_readme()
            return
        
        # 加载所有 PNG/JPG 图像
        for ext in ['*.png', '*.jpg', '*.jpeg']:
            for template_path in self.templates_dir.glob(ext):
                try:
                    template = cv2.imread(str(template_path))
                    if template is not None:
                        # 转换为灰度图
                        gray_template = cv2.cvtColor(template, cv2.COLOR_BGR2GRAY)
                        self.templates.append({
                            'name': template_path.stem,
                            'image': template,
                            'gray': gray_template,
                            'path': str(template_path)
                        })
                        print(f"✓ 加载模板: {template_path.name} ({template.shape})")
                except Exception as e:
                    print(f"✗ 加载模板失败 {template_path.name}: {e}")
        
        print(f"共加载 {len(self.templates)} 个模板图像")
    
    def _create_placeholder_readme(self):
        """创建占位README文件"""
        readme_path = self.templates_dir / "README.md"
        with open(readme_path, 'w', encoding='utf-8') as f:
            f.write("""# 星际酒馆模式检测模板

## 说明

请在此目录放置星际酒馆对战界面的特征图像,例如:

1. **UI 元素截图** - 只在酒馆模式出现的UI元素
   - 例如: 酒馆模式特有的按钮、图标、文字
   
2. **特征区域** - 酒馆界面的特征部分
   - 例如: 特定的背景图案、装饰元素
   
3. **文字标识** - 包含"星际酒馆"等文字的区域

## 图像要求

- 格式: PNG (推荐) 或 JPG
- 尺寸: 建议 100x100 到 500x500 像素
- 内容: 尽量截取清晰、独特的特征
- 数量: 建议 3-5 个不同的特征

## 命名建议

- `tavern_button.png` - 酒馆按钮
- `tavern_title.png` - 标题文字
- `tavern_icon.png` - 特有图标
- `tavern_bg_feature.png` - 背景特征

## 如何获取

1. 进入星际争霸 II 游戏
2. 进入星际酒馆对战模式
3. 使用截图工具截取特征区域
4. 保存到此目录
5. 重启识别服务

## 测试

放置模板后,启动识别服务会自动加载。
可以通过调用 /recognize 接口测试识别效果。
""")
        print(f"已创建说明文件: {readme_path}")
    
    def detect(self, screenshot):
        """
        检测截图中是否包含星际酒馆特征
        :param screenshot: OpenCV 图像 (BGR格式)
        :return: (match_results, avg_confidence, matched_templates)
                match_results: {template_name: confidence} - 所有模板的匹配度
                avg_confidence: float - 所有模板的平均匹配度
                matched_templates: list - 匹配成功的模板详情
        """
        if len(self.templates) == 0:
            print("警告: 没有加载任何模板,无法进行检测")
            return {}, 0.0, []
        
        # 转换为灰度图
        gray_screenshot = cv2.cvtColor(screenshot, cv2.COLOR_BGR2GRAY)
        
        match_results = {}
        matched_templates = []
        total_score = 0.0
        
        # 对每个模板进行匹配
        for template_info in self.templates:
            template = template_info['gray']
            template_name = template_info['name']
            
            # 模板匹配
            result = cv2.matchTemplate(gray_screenshot, template, cv2.TM_CCOEFF_NORMED)
            min_val, max_val, min_loc, max_loc = cv2.minMaxLoc(result)
            
            # 记录所有模板的匹配结果
            match_results[template_name] = float(max_val)
            total_score += max_val
            
            print(f"  模板 '{template_name}': 匹配度 = {max_val:.3f}")
            
            # 如果匹配度足够高,加入匹配列表
            threshold = 0.7  # 匹配阈值
            if max_val >= threshold:
                matched_templates.append({
                    'name': template_name,
                    'confidence': float(max_val),
                    'position': max_loc
                })
                print(f"    ✓ 超过阈值 {threshold}")
        
        # 计算平均置信度
        avg_confidence = total_score / len(self.templates) if self.templates else 0.0
        
        print(f"检测完成: 平均置信度={avg_confidence:.3f}, " +
              f"匹配数量={len(matched_templates)}/{len(self.templates)}")
        
        return match_results, avg_confidence, matched_templates
    
    def detect_advanced(self, screenshot):
        """
        高级检测: 使用特征点匹配
        :param screenshot: OpenCV 图像
        :return: (is_tavern, confidence, details)
        """
        # TODO: 实现 ORB/SIFT 特征点匹配
        # 更鲁棒,对缩放、旋转更不敏感
        return self.detect(screenshot)
    
    def visualize_matches(self, screenshot, output_path="debug_matches.png"):
        """
        可视化匹配结果,用于调试
        :param screenshot: 输入截图
        :param output_path: 输出文件路径
        """
        is_tavern, confidence, matched = self.detect(screenshot)
        
        result_img = screenshot.copy()
        
        for match in matched:
            # 在匹配位置画矩形
            pos = match['position']
            # 需要模板的尺寸来画矩形
            # 这里简化处理,只画一个点
            cv2.circle(result_img, pos, 10, (0, 255, 0), 2)
            cv2.putText(result_img, match['name'], 
                       (pos[0], pos[1] - 10),
                       cv2.FONT_HERSHEY_SIMPLEX, 0.5, (0, 255, 0), 1)
        
        # 添加总体结果文字
        status_text = f"Tavern: {'YES' if is_tavern else 'NO'} ({confidence:.2f})"
        cv2.putText(result_img, status_text, (10, 30),
                   cv2.FONT_HERSHEY_SIMPLEX, 1, (0, 255, 0) if is_tavern else (0, 0, 255), 2)
        
        cv2.imwrite(output_path, result_img)
        print(f"可视化结果已保存到: {output_path}")


# 测试代码
if __name__ == "__main__":
    detector = TavernDetector()
    
    # 测试图像
    test_image_path = "test_screenshot.png"
    if os.path.exists(test_image_path):
        img = cv2.imread(test_image_path)
        is_tavern, conf, matches = detector.detect(img)
        print(f"\n测试结果: 是否酒馆={is_tavern}, 置信度={conf:.2f}")
        print(f"匹配模板: {[m['name'] for m in matches]}")
        
        # 生成可视化结果
        detector.visualize_matches(img)
    else:
        print(f"测试图像不存在: {test_image_path}")
        print("请将截图保存为 test_screenshot.png 进行测试")

