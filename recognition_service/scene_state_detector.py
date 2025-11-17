"""
场景+状态检测器
支持两层识别：
1. 场景（Scene）- 游戏处于哪个阶段
2. 状态（State）- 该场景下的具体状态（如选定的角色）
"""
import cv2
import numpy as np
import json
import os
from pathlib import Path


class SceneStateDetector:
    """场景和状态检测器"""
    
    def __init__(self, config_path="config_v2.json"):
        """
        初始化检测器
        :param config_path: 配置文件路径
        """
        self.config_path = config_path
        self.config = self._load_config()
        self.scenes = {}
        self.states = {}
        self._load_all()
    
    def _load_config(self):
        """加载配置文件"""
        if not os.path.exists(self.config_path):
            print(f"警告: 配置文件不存在: {self.config_path}")
            return {"scenes": {}, "states": {}, "matching_params": {}}
        
        try:
            with open(self.config_path, 'r', encoding='utf-8') as f:
                config = json.load(f)
            print(f"✓ 已加载配置文件: {self.config_path}")
            return config
        except Exception as e:
            print(f"错误: 无法加载配置文件: {e}")
            return {"scenes": {}, "states": {}, "matching_params": {}}
    
    def _load_all(self):
        """加载所有场景和状态模板"""
        self._load_scenes()
        self._load_states()
    
    def _load_scenes(self):
        """加载场景模板"""
        scenes_config = self.config.get("scenes", {})
        
        for scene_id, scene_config in scenes_config.items():
            if not scene_config.get("enabled", True):
                print(f"  跳过未启用的场景: {scene_id}")
                continue
            
            templates = self._load_templates(scene_config.get("templates", []))
            
            self.scenes[scene_id] = {
                "config": scene_config,
                "templates": templates
            }
        
        print(f"✓ 已加载 {len(self.scenes)} 个场景")
    
    def _load_states(self):
        """加载状态模板（支持分场景配置）"""
        states_config = self.config.get("states", {})
        
        for state_id, state_config in states_config.items():
            if state_id == "selected_hero":
                # 加载英雄识别模板（新结构：heroes是字典，每个英雄有scenes字段）
                heroes = {}
                heroes_config = state_config.get("heroes", {})
                
                # 支持新旧两种格式
                if isinstance(heroes_config, list):
                    # 旧格式：heroes是列表
                    for hero_config in heroes_config:
                        hero_name = hero_config["name"]
                        hero_templates = self._load_templates(hero_config.get("templates", []))
                        
                        heroes[hero_name] = {
                            "display_name": hero_config.get("display_name", hero_name),
                            "templates_by_scene": {},  # 旧格式：所有场景共用模板
                            "templates": hero_templates  # 向后兼容
                        }
                        
                        print(f"  ✓ 已加载英雄(旧格式): {hero_config.get('display_name', hero_name)} ({len(hero_templates)} 个模板)")
                else:
                    # 新格式：heroes是字典，每个英雄有scenes字段
                    for hero_name, hero_config in heroes_config.items():
                        display_name = hero_config.get("display_name", hero_name)
                        templates_by_scene = {}
                        total_templates = 0
                        
                        # 加载每个场景的模板
                        scenes_config = hero_config.get("scenes", {})
                        for scene_id, scene_templates_config in scenes_config.items():
                            scene_templates = self._load_templates(scene_templates_config.get("templates", []))
                            templates_by_scene[scene_id] = scene_templates
                            total_templates += len(scene_templates)
                            print(f"    - {scene_id}: {len(scene_templates)} 个模板")
                        
                        heroes[hero_name] = {
                            "display_name": display_name,
                            "templates_by_scene": templates_by_scene
                        }
                        
                        print(f"  ✓ 已加载英雄: {display_name} (共 {total_templates} 个模板，分 {len(templates_by_scene)} 个场景)")
                
                self.states[state_id] = {
                    "config": state_config,
                    "heroes": heroes
                }
        
        print(f"✓ 已加载 {len(self.states)} 个状态")
    
    def _load_templates(self, template_configs):
        """加载模板图像"""
        templates = []
        
        for template_config in template_configs:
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
                "name": template_config.get("name", os.path.basename(template_file)),
                "image": template_img,
                "gray": template_gray,
                "weight": template_config.get("weight", 1.0),
                "min_confidence": template_config.get("min_confidence", 0.7)
            })
        
        return templates
    
    def detect_scene(self, screenshot):
        """
        检测当前场景
        :param screenshot: OpenCV 图像 (BGR格式)
        :return: dict {
            "scene": str,           # 场景ID
            "matched": bool,        # 是否匹配到场景
            "confidence": float,    # 置信度
            "details": dict         # 详细匹配信息
        }
        """
        gray_screenshot = cv2.cvtColor(screenshot, cv2.COLOR_BGR2GRAY)
        
        best_scene = None
        best_confidence = 0.0
        best_details = {}
        
        # 检查所有场景
        for scene_id, scene_data in self.scenes.items():
            templates = scene_data["templates"]
            decision_rules = scene_data["config"].get("decision_rules", {})
            
            if not templates:
                continue
            
            # 匹配模板
            match_results, confidence = self._match_templates(
                gray_screenshot, templates, decision_rules
            )
            
            if confidence > best_confidence:
                best_confidence = confidence
                best_scene = scene_id
                best_details = match_results
        
        # 判断是否匹配
        matched = best_confidence >= 0.6  # 最低阈值
        
        return {
            "scene": best_scene if matched else None,
            "matched": matched,
            "confidence": best_confidence,
            "details": best_details
        }
    
    def detect_state(self, screenshot, scene_id):
        """
        检测当前场景下的状态
        :param screenshot: OpenCV 图像 (BGR格式)
        :param scene_id: 当前场景ID
        :return: dict {
            "state_type": str,      # 状态类型（如 "selected_hero"）
            "state_value": str,     # 状态值（如 "zeratul"）
            "display_name": str,    # 显示名称（如 "泽拉图"）
            "confidence": float,    # 置信度
            "matched": bool         # 是否匹配到状态
        }
        """
        gray_screenshot = cv2.cvtColor(screenshot, cv2.COLOR_BGR2GRAY)
        
        # 目前只支持 selected_hero 状态
        if "selected_hero" not in self.states:
            return {
                "state_type": "selected_hero",
                "state_value": None,
                "display_name": None,
                "confidence": 0.0,
                "matched": False
            }
        
        hero_state = self.states["selected_hero"]
        applicable_scenes = hero_state["config"].get("applicable_scenes", [])
        
        # 检查当前场景是否适用
        if scene_id not in applicable_scenes:
            return {
                "state_type": "selected_hero",
                "state_value": None,
                "display_name": None,
                "confidence": 0.0,
                "matched": False,
                "error": f"Scene {scene_id} not applicable for hero detection"
            }
        
        # 检测选定的英雄（可能有多个）
        detected_heroes = []  # [(hero_name, confidence, display_name), ...]
        
        print(f"[DEBUG] 开始检测英雄，场景: {scene_id}")
        print(f"[DEBUG] 可用英雄数量: {len(hero_state['heroes'])}")
        
        for hero_name, hero_data in hero_state["heroes"].items():
            print(f"[DEBUG] 检查英雄: {hero_name} ({hero_data.get('display_name', hero_name)})")
            
            # 根据场景选择模板（支持新旧格式）
            templates = []
            if "templates_by_scene" in hero_data and hero_data["templates_by_scene"]:
                # 新格式：使用场景特定的模板
                print(f"  使用新格式，templates_by_scene keys: {list(hero_data['templates_by_scene'].keys())}")
                if scene_id in hero_data["templates_by_scene"]:
                    templates = hero_data["templates_by_scene"][scene_id]
                    print(f"  找到场景 {scene_id} 的模板，数量: {len(templates)}")
                else:
                    # 如果当前场景没有特定模板，跳过该英雄
                    print(f"  场景 {scene_id} 没有特定模板，跳过")
                    continue
            elif "templates" in hero_data:
                # 旧格式：使用通用模板
                templates = hero_data["templates"]
                print(f"  使用旧格式，模板数量: {len(templates)}")
            else:
                # 没有模板，跳过
                print(f"  没有找到模板，跳过")
                continue
            
            if not templates:
                print(f"  模板列表为空，跳过")
                continue
            
            hero_max_confidence = 0.0
            best_template_confidence = 0.0
            
            # 匹配英雄模板，找到该英雄的最高置信度
            for idx, template in enumerate(templates):
                result = cv2.matchTemplate(
                    gray_screenshot, 
                    template["gray"], 
                    cv2.TM_CCOEFF_NORMED
                )
                min_val, max_val, min_loc, max_loc = cv2.minMaxLoc(result)
                
                confidence = float(max_val)
                min_conf_threshold = template.get("min_confidence", 0.7)
                
                print(f"    模板 {idx}: confidence={confidence:.3f}, min_confidence={min_conf_threshold:.3f}, matched={confidence >= min_conf_threshold}")
                
                if confidence > best_template_confidence:
                    best_template_confidence = confidence
                
                if confidence > hero_max_confidence and confidence >= min_conf_threshold:
                    hero_max_confidence = confidence
            
            print(f"  英雄 {hero_name}: 最高置信度={hero_max_confidence:.3f}, 最佳模板置信度={best_template_confidence:.3f}")
            
            # 如果该英雄的置信度足够高，添加到列表
            min_confidence = hero_state["config"].get("decision_rules", {}).get("min_confidence", 0.7)
            print(f"  决策规则 min_confidence: {min_confidence}")
            
            if hero_max_confidence >= min_confidence:
                detected_heroes.append((
                    hero_name, 
                    hero_max_confidence,
                    hero_data["display_name"]
                ))
                print(f"  ✓ 英雄 {hero_name} 匹配成功！")
            else:
                print(f"  ✗ 英雄 {hero_name} 置信度不足: {hero_max_confidence:.3f} < {min_confidence}")
        
        # 按置信度排序
        detected_heroes.sort(key=lambda x: x[1], reverse=True)
        
        # 提取英雄名称列表
        hero_names = [h[0] for h in detected_heroes]
        display_names = [h[2] for h in detected_heroes]
        avg_confidence = sum(h[1] for h in detected_heroes) / len(detected_heroes) if detected_heroes else 0.0
        
        # 调试输出
        print(f"[DEBUG] detect_state (scene={scene_id}):")
        print(f"  检测到 {len(detected_heroes)} 个英雄: {hero_names}")
        print(f"  平均置信度: {avg_confidence:.3f}")
        print(f"  matched: {len(hero_names) > 0}")
        
        return {
            "state_type": "selected_hero",
            "state_values": hero_names,  # 多个英雄
            "display_names": display_names,  # 多个显示名称
            "confidence": avg_confidence,
            "matched": len(hero_names) > 0,
            # 向后兼容旧字段
            "state_value": hero_names[0] if hero_names else None,
            "display_name": display_names[0] if display_names else None
        }
    
    def _match_templates(self, gray_screenshot, templates, decision_rules):
        """
        匹配模板组
        :return: (match_results: dict, overall_confidence: float)
        """
        match_results = {}
        total_weighted_score = 0.0
        total_weight = 0.0
        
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
                "matched": confidence >= min_confidence
            }
            
            if confidence >= min_confidence:
                total_weighted_score += confidence * weight
                total_weight += weight
            
            # 早停检查
            if total_weight > 0:
                current_score = total_weighted_score / total_weight
                if current_score >= min_weighted_score:
                    break
        
        overall_confidence = total_weighted_score / total_weight if total_weight > 0 else 0.0
        
        return match_results, overall_confidence
    
    def detect_scene(self, screenshot, scene_name=None):
        """
        检测指定场景及其状态（主API for app.py）
        :param screenshot: OpenCV 图像 (BGR格式)
        :param scene_name: 场景名称，如果为None则自动检测
        :return: dict {
            "scene": str,
            "scene_matched": bool,
            "states": list[str],
            "state_matched": bool,
            "confidence": float,
            "details": dict
        }
        """
        # 如果指定了场景，直接检测该场景
        if scene_name:
            scene_result = self._detect_specific_scene(screenshot, scene_name)
        else:
            scene_result = self._detect_any_scene(screenshot)
        
        # 检测状态
        state_result = {
            "state_values": [],
            "matched": False,
            "confidence": 0.0
        }
        
        print(f"[DEBUG] detect_scene (scene_name={scene_name}):")
        print(f"  scene_result matched: {scene_result.get('matched')}")
        print(f"  scene_result scene: {scene_result.get('scene')}")
        
        if scene_result["matched"] and scene_result["scene"]:
            state_result = self.detect_state(screenshot, scene_result["scene"])
            print(f"  state_result: {state_result}")
        else:
            print(f"  跳过状态检测: scene未匹配或scene为空")
        
        # 组合结果
        result = {
            "scene": scene_result["scene"],
            "scene_matched": scene_result["matched"],
            "states": state_result.get("state_values", []),
            "state_matched": state_result.get("matched", False),
            "confidence": scene_result["confidence"],
            "details": scene_result.get("details", {})
        }
        
        print(f"[DEBUG] detect_scene 最终返回:")
        print(f"  states: {result['states']}")
        print(f"  state_matched: {result['state_matched']}")
        
        return result
    
    def _detect_specific_scene(self, screenshot, scene_id):
        """检测特定场景"""
        gray_screenshot = cv2.cvtColor(screenshot, cv2.COLOR_BGR2GRAY)
        
        if scene_id not in self.scenes:
            return {
                "scene": scene_id,
                "matched": False,
                "confidence": 0.0,
                "details": {}
            }
        
        scene_data = self.scenes[scene_id]
        templates = scene_data["templates"]
        decision_rules = scene_data["config"].get("decision_rules", {})
        
        if not templates:
            return {
                "scene": scene_id,
                "matched": False,
                "confidence": 0.0,
                "details": {}
            }
        
        # 匹配模板
        match_results, confidence = self._match_templates(
            gray_screenshot, templates, decision_rules
        )
        
        # 判断是否匹配
        min_confidence = decision_rules.get("min_confidence", 0.6)
        matched = confidence >= min_confidence
        
        return {
            "scene": scene_id,
            "matched": matched,
            "confidence": confidence,
            "details": match_results
        }
    
    def _detect_any_scene(self, screenshot):
        """自动检测场景"""
        gray_screenshot = cv2.cvtColor(screenshot, cv2.COLOR_BGR2GRAY)
        
        best_scene = None
        best_confidence = 0.0
        best_details = {}
        
        # 检查所有场景
        for scene_id, scene_data in self.scenes.items():
            templates = scene_data["templates"]
            decision_rules = scene_data["config"].get("decision_rules", {})
            
            if not templates:
                continue
            
            # 匹配模板
            match_results, confidence = self._match_templates(
                gray_screenshot, templates, decision_rules
            )
            
            if confidence > best_confidence:
                best_confidence = confidence
                best_scene = scene_id
                best_details = match_results
        
        # 判断是否匹配
        matched = best_confidence >= 0.6  # 最低阈值
        
        return {
            "scene": best_scene if matched else None,
            "matched": matched,
            "confidence": best_confidence,
            "details": best_details
        }
    
    def detect_full(self, screenshot):
        """
        完整检测：同时检测场景和状态（向后兼容）
        :param screenshot: OpenCV 图像
        :return: dict {
            "scene": {...},
            "state": {...}
        }
        """
        scene_result = self._detect_any_scene(screenshot)
        
        state_result = {
            "state_type": None,
            "state_values": [],
            "display_names": [],
            "confidence": 0.0,
            "matched": False
        }
        
        # 如果检测到场景，尝试检测状态
        if scene_result["matched"] and scene_result["scene"]:
            state_result = self.detect_state(screenshot, scene_result["scene"])
        
        return {
            "scene": scene_result,
            "state": state_result
        }


# 测试代码
if __name__ == "__main__":
    detector = SceneStateDetector()
    
    test_image_path = "test_screenshot.png"
    if os.path.exists(test_image_path):
        img = cv2.imread(test_image_path)
        result = detector.detect_full(img)
        
        print(f"\n=== 检测结果 ===")
        print(f"场景: {result['scene']['scene']}")
        print(f"场景匹配: {result['scene']['matched']}")
        print(f"场景置信度: {result['scene']['confidence']:.3f}")
        
        if result['state']['matched']:
            print(f"\n状态: {result['state']['state_type']}")
            print(f"值: {result['state']['display_name']} ({result['state']['state_value']})")
            print(f"置信度: {result['state']['confidence']:.3f}")
    else:
        print(f"测试图像不存在: {test_image_path}")

