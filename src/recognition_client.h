#pragma once
#include "screen_capture.h"
#include <string>

struct RecognitionRequest {
    ImageData image;
    std::string mode;  // "tavern_detect", "card_name", "shadow_count"
    
    RecognitionRequest() {}
    RecognitionRequest(const ImageData& img, const std::string& m) : image(img), mode(m) {}
};

struct RecognitionResponse {
    bool success;
    std::string result;        // Main result (e.g., "tavern", "card_name")
    float confidence;          // Confidence score 0.0 - 1.0
    std::string errorMessage;
    
    // Scene and state detection
    std::string scene;                // 场景名称 (e.g., "hero_selection", "tavern_prepare")
    std::vector<std::string> states;  // 状态列表 (e.g., ["zeratul", "artanis"])
    bool sceneMatched;                // 场景是否匹配
    bool stateMatched;                // 状态是否匹配（至少有一个状态匹配）
    
    // Legacy fields (deprecated, kept for compatibility)
    int shadowCount;           // For shadow detection
    bool isTavernMode;         // For tavern detection (now use sceneMatched)
    
    RecognitionResponse() : success(false), confidence(0.0f), 
                           sceneMatched(false), stateMatched(false),
                           shadowCount(0), isTavernMode(false) {}
};

class RecognitionClient {
public:
    RecognitionClient();
    
    // Configure service endpoint
    void SetServiceUrl(const std::string& url);
    std::string GetServiceUrl() const { return serviceUrl_; }
    
    // Check if service is available
    bool IsServiceAvailable();
    
    // Scene and state detection (new API)
    RecognitionResponse DetectScene(const ImageData& image, const std::string& sceneName);
    
    // Convenience methods for specific scenes
    RecognitionResponse DetectHeroSelection(const ImageData& image) { 
        return DetectScene(image, "hero_selection"); 
    }
    RecognitionResponse DetectTavernPrepare(const ImageData& image) { 
        return DetectScene(image, "tavern_prepare"); 
    }
    RecognitionResponse DetectTavernBattle(const ImageData& image) { 
        return DetectScene(image, "tavern_battle"); 
    }
    
    // Legacy methods (deprecated)
    RecognitionResponse DetectTavernMode(const ImageData& image);
    RecognitionResponse RecognizeCardName(const ImageData& image);
    RecognitionResponse DetectShadowCount(const ImageData& image);
    
    // Generic request
    RecognitionResponse SendRequest(const RecognitionRequest& request);
    
private:
    std::string serviceUrl_;
    
    // HTTP utilities
    std::string PostImage(const std::string& endpoint, const ImageData& image, const std::string& mode);
    RecognitionResponse ParseResponse(const std::string& jsonResponse);
    
    // Image encoding
    static std::vector<unsigned char> EncodePNG(const ImageData& image);
    static std::string Base64Encode(const std::vector<unsigned char>& data);
};

