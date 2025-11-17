"""
场景检测器 - 基于配置文件的灵活场景匹配
支持多种场景（酒馆任意阶段、准备阶段、战斗阶段等）
"""
import cv2
import numpy as np
import json
import os
from pathlib import Path


class ScenarioDetector:
    """场景检测器，根据配置文件进行灵活的模板匹配和决策"""
    
    def __init__(self, config_path="config.json"):
        """
        初始化场景检测器
        :param config_path: 配置文件路径
        """
        self.config_path = config_path
        self.config = self._load_config()
        self.scenarios = {}
        self._load_scenarios()
    
    def _load_config(self):
        """加载配置文件"""
        if not os.path.exists(self.config_path):
            print(f"警告: 配置文件不存在: {self.config_path}")
            return {"scenarios": {}, "matching_params": {}}
        
        try:
            with open(self.config_path, 'r', encoding='utf-8') as f:
                config = json.load(f)
            print(f"✓ 已加载配置文件: {self.config_path}")
            return config
        except Exception as e:
            print(f"错误: 无法加载配置文件: {e}")
            return {"scenarios": {}, "matching_params": {}}
    
    def _load_scenarios(self):
        """加载所有场景的模板"""
        scenarios_config = self.config.get("scenarios", {})
        
        for scenario_id, scenario_config in scenarios_config.items():
            # 跳过未启用的场景
            if not scenario_config.get("enabled", True):
                print(f"  跳过未启用的场景: {scenario_id}")
                continue
            
            templates = []
            for template_config in scenario_config.get("templates", []):
                template_file = template_config["file"]
                
                # 支持相对路径
                if not os.path.isabs(template_file):
                    template_file = os.path.join(
                        os.path.dirname(self.config_path),
                        template_file
                    )
                
                if not os.path.exists(template_file):
                    print(f"  警告: 模板文件不存在: {template_file}")
                    continue
                
                # 加载模板图像
                template_img = cv2.imread(template_file)
                if template_img is None:
                    print(f"  警告: 无法加载模板: {template_file}")
                    continue
                
                # 转换为灰度图
                template_gray = cv2.cvtColor(template_img, cv2.COLOR_BGR2GRAY)
                
                templates.append({
                    "name": template_config["name"],
                    "image": template_img,
                    "gray": template_gray,
                    "weight": template_config.get("weight", 1.0),
                    "min_confidence": template_config.get("min_confidence", 0.7),
                    "required": template_config.get("required", False)
                })
                
                print(f"  ✓ 已加载模板: {template_config['name']} (场景: {scenario_id})")
            
            self.scenarios[scenario_id] = {
                "config": scenario_config,
                "templates": templates
            }
        
        print(f"✓ 已加载 {len(self.scenarios)} 个场景")
    
    def detect(self, screenshot, scenario_id="tavern_any"):
        """
        检测指定场景
        :param screenshot: OpenCV 图像 (BGR格式)
        :param scenario_id: 场景ID（如 "tavern_any", "tavern_prepare"等）
        :return: dict {
            "matched": bool,           # 是否匹配
            "confidence": float,       # 总体置信度
            "scenario": str,           # 场景ID
            "details": dict,           # 详细信息（各模板匹配结果）
            "extra_data": dict         # 额外数据（不同场景可能返回不同数据）
        }
        """
        if scenario_id not in self.scenarios:
            return {
                "matched": False,
                "confidence": 0.0,
                "scenario": scenario_id,
                "details": {},
                "extra_data": {},
                "error": f"未知场景: {scenario_id}"
            }
        
        scenario = self.scenarios[scenario_id]
        templates = scenario["templates"]
        decision_rules = scenario["config"].get("decision_rules", {})
        
        if not templates:
            return {
                "matched": False,
                "confidence": 0.0,
                "scenario": scenario_id,
                "details": {},
                "extra_data": {},
                "error": "场景没有配置模板"
            }
        
        # 转换为灰度图
        gray_screenshot = cv2.cvtColor(screenshot, cv2.COLOR_BGR2GRAY)
        
        # 对每个模板进行匹配
        match_results = {}
        matched_count = 0
        total_weighted_score = 0.0
        total_weight = 0.0
        
        # 优化：启用早停策略
        early_stop_enabled = True
        min_weighted_score = decision_rules.get("min_weighted_score", 0.5)
        
        for template in templates:
            template_name = template["name"]
            template_gray = template["gray"]
            min_confidence = template["min_confidence"]
            weight = template["weight"]
            
            # 模板匹配
            result = cv2.matchTemplate(gray_screenshot, template_gray, cv2.TM_CCOEFF_NORMED)
            min_val, max_val, min_loc, max_loc = cv2.minMaxLoc(result)
            
            confidence = float(max_val)
            match_results[template_name] = {
                "confidence": confidence,
                "matched": confidence >= min_confidence,
                "position": max_loc,
                "weight": weight
            }
            
            print(f"  模板 '{template_name}': 匹配度={confidence:.3f}, " +
                  f"阈值={min_confidence:.3f}, 匹配={'✓' if confidence >= min_confidence else '✗'}")
            
            if confidence >= min_confidence:
                matched_count += 1
                total_weighted_score += confidence * weight
                total_weight += weight
            
            # 早停：检查当前加权分数是否已经满足要求
            if early_stop_enabled and total_weight > 0:
                current_weighted_score = total_weighted_score / total_weight
                # 如果当前加权分数已经达标，可以提前结束
                if current_weighted_score >= min_weighted_score:
                    print(f"  ⚡ 早停: 当前加权分数已达标 ({current_weighted_score:.3f} >= {min_weighted_score:.3f}), 跳过剩余 {len(templates) - len(match_results)} 个模板")
                    break
        
        # 根据决策规则判断是否匹配
        matched = self._apply_decision_rules(
            match_results, 
            decision_rules, 
            matched_count,
            len(templates)
        )
        
        # 计算总体置信度
        if total_weight > 0:
            overall_confidence = total_weighted_score / total_weight
        else:
            # 如果没有权重，使用平均值
            confidences = [r["confidence"] for r in match_results.values()]
            overall_confidence = np.mean(confidences) if confidences else 0.0
        
        print(f"场景 '{scenario_id}' 检测结果: 匹配={matched}, " +
              f"置信度={overall_confidence:.3f}, 匹配数={matched_count}/{len(templates)}")
        
        return {
            "matched": matched,
            "confidence": float(overall_confidence),
            "scenario": scenario_id,
            "details": match_results,
            "extra_data": self._extract_extra_data(scenario_id, screenshot, match_results)
        }
    
    def _apply_decision_rules(self, match_results, decision_rules, matched_count, total_count):
        """
        应用决策规则判断是否匹配
        :param match_results: 各模板匹配结果
        :param decision_rules: 决策规则配置
        :param matched_count: 匹配的模板数量
        :param total_count: 总模板数量
        :return: bool 是否匹配
        """
        # 规则1: 加权分数
        min_weighted_score = decision_rules.get("min_weighted_score", 0.5)
        
        total_score = 0.0
        total_weight = 0.0
        for result in match_results.values():
            if result["matched"]:
                total_score += result["confidence"] * result["weight"]
                total_weight += result["weight"]
        
        weighted_score = total_score / total_weight if total_weight > 0 else 0.0
        
        if weighted_score >= min_weighted_score:
            print(f"  ✓ 加权分数达标: {weighted_score:.3f} >= {min_weighted_score:.3f}")
            return True
        
        # 规则2: 后备策略组
        fallback_groups = decision_rules.get("fallback_groups", [])
        
        for group in fallback_groups:
            if self._check_fallback_group(group, match_results, matched_count):
                print(f"  ✓ 后备策略匹配: {group.get('description', '未命名规则')}")
                return True
        
        print(f"  ✗ 所有规则均未匹配")
        return False
    
    def _check_fallback_group(self, group, match_results, matched_count):
        """
        检查后备策略组是否满足
        :param group: 策略组配置
        :param match_results: 匹配结果
        :param matched_count: 已匹配数量
        :return: bool
        """
        # 策略1: 最小匹配数量
        if "min_matches" in group:
            min_matches = group["min_matches"]
            min_avg_conf = group.get("min_avg_confidence", 0.0)
            
            if matched_count >= min_matches:
                # 检查平均置信度
                matched_confidences = [
                    r["confidence"] for r in match_results.values() if r["matched"]
                ]
                avg_conf = np.mean(matched_confidences) if matched_confidences else 0.0
                
                if avg_conf >= min_avg_conf:
                    return True
        
        # 策略2: 指定模板必须匹配
        if "required_templates" in group:
            required = group["required_templates"]
            min_conf = group.get("min_confidence", 0.7)
            
            all_required_matched = all(
                match_results.get(name, {}).get("confidence", 0.0) >= min_conf
                for name in required
            )
            
            if all_required_matched:
                return True
        
        return False
    
    def _extract_extra_data(self, scenario_id, screenshot, match_results):
        """
        提取额外数据（不同场景可能需要不同的额外信息）
        :param scenario_id: 场景ID
        :param screenshot: 截图
        :param match_results: 匹配结果
        :return: dict 额外数据
        """
        extra_data = {}
        
        # 未来可以针对不同场景返回不同数据
        # 例如：战斗阶段可能需要识别当前回合数、剩余血量等
        
        return extra_data
    
    def reload_config(self):
        """重新加载配置（用于热更新）"""
        print("重新加载配置...")
        self.config = self._load_config()
        self.scenarios = {}
        self._load_scenarios()
        print("✓ 配置重新加载完成")


# 测试代码
if __name__ == "__main__":
    detector = ScenarioDetector()
    
    # 测试图像
    test_image_path = "test_screenshot.png"
    if os.path.exists(test_image_path):
        img = cv2.imread(test_image_path)
        result = detector.detect(img, "tavern_any")
        
        print(f"\n=== 检测结果 ===")
        print(f"匹配: {result['matched']}")
        print(f"置信度: {result['confidence']:.3f}")
        print(f"场景: {result['scenario']}")
        print(f"\n详细信息:")
        for template_name, details in result['details'].items():
            print(f"  {template_name}: {details['confidence']:.3f} ({'✓' if details['matched'] else '✗'})")
    else:
        print(f"测试图像不存在: {test_image_path}")
        print("提示: 将测试截图保存为 test_screenshot.png 进行测试")

