#ifndef NOMINMAX
#define NOMINMAX
#endif

#include "recognition_client.h"
#include "logger.h"
#include <Windows.h>
#include <winhttp.h>
#include <nlohmann/json.hpp>
#include <sstream>

#pragma comment(lib, "winhttp.lib")

using json = nlohmann::json;

RecognitionClient::RecognitionClient() : serviceUrl_("http://localhost:5000") {
}

void RecognitionClient::SetServiceUrl(const std::string& url) {
    serviceUrl_ = url;
}

bool RecognitionClient::IsServiceAvailable() {
    // Try to send a ping request
    try {
        // Simple HTTP GET to /ping endpoint
        std::string response = PostImage("/ping", ImageData(), "ping");
        return !response.empty();
    } catch (...) {
        return false;
    }
}

// New API: Scene detection
RecognitionResponse RecognitionClient::DetectScene(const ImageData& image, const std::string& sceneName) {
    RecognitionRequest request(image, sceneName);
    return SendRequest(request);
}

// Legacy API (kept for compatibility)
RecognitionResponse RecognitionClient::DetectTavernMode(const ImageData& image) {
    RecognitionRequest request(image, "tavern_any");
    return SendRequest(request);
}

RecognitionResponse RecognitionClient::RecognizeCardName(const ImageData& image) {
    RecognitionRequest request(image, "card_name");
    return SendRequest(request);
}

RecognitionResponse RecognitionClient::DetectShadowCount(const ImageData& image) {
    RecognitionRequest request(image, "shadow_count");
    return SendRequest(request);
}

RecognitionResponse RecognitionClient::SendRequest(const RecognitionRequest& request) {
    RecognitionResponse response;
    
    try {
        std::string jsonResponse = PostImage("/recognize", request.image, request.mode);
        response = ParseResponse(jsonResponse);
    } catch (const std::exception& e) {
        response.success = false;
        response.errorMessage = e.what();
    }
    
    return response;
}

std::string RecognitionClient::PostImage(const std::string& endpoint, const ImageData& image, const std::string& mode) {
    // Parse service URL
    std::wstring wServiceUrl(serviceUrl_.begin(), serviceUrl_.end());
    
    // Extract host and port from URL (assume http://localhost:5000)
    std::wstring host = L"localhost";
    int port = 5000;
    
    // Initialize WinHTTP
    HINTERNET hSession = WinHttpOpen(
        L"TavernZeratoGuess/1.0",
        WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
        WINHTTP_NO_PROXY_NAME,
        WINHTTP_NO_PROXY_BYPASS,
        0
    );
    
    if (!hSession) {
        return "{}";
    }
    
    // Connect to server
    HINTERNET hConnect = WinHttpConnect(hSession, host.c_str(), port, 0);
    if (!hConnect) {
        WinHttpCloseHandle(hSession);
        return "{}";
    }
    
    // Create request
    std::wstring wEndpoint(endpoint.begin(), endpoint.end());
    HINTERNET hRequest = WinHttpOpenRequest(
        hConnect,
        L"POST",
        wEndpoint.c_str(),
        nullptr,
        WINHTTP_NO_REFERER,
        WINHTTP_DEFAULT_ACCEPT_TYPES,
        0
    );
    
    if (!hRequest) {
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        return "{}";
    }
    
    // Prepare JSON body
    json requestBody;
    requestBody["scenario"] = mode;  // mode参数现在作为scenario传递
    
    if (image.IsValid()) {
        // 直接发送原始像素数据
        // 本地回环网络带宽很高，无需压缩（压缩反而更慢）
        std::vector<unsigned char> rawData = image.pixels;
        std::string base64Data = Base64Encode(rawData);
        
        // 调试输出
        Logger::Log("[DEBUG] 图像数据: width=%d, height=%d, 原始像素大小=%zu, Base64大小=%zu",
               image.width, image.height, rawData.size(), base64Data.size());
        
        requestBody["image"] = base64Data;
        requestBody["width"] = image.width;
        requestBody["height"] = image.height;
    }
    
    std::string jsonStr = requestBody.dump();
    
    // 调试输出
    Logger::Log("[DEBUG] JSON请求大小: %zu 字节", jsonStr.size());
    
    // Set headers
    std::wstring headers = L"Content-Type: application/json\r\n";
    
    // Send request
    BOOL bResults = WinHttpSendRequest(
        hRequest,
        headers.c_str(),
        -1,
        (LPVOID)jsonStr.c_str(),
        jsonStr.length(),
        jsonStr.length(),
        0
    );
    
    std::string response;
    
    if (bResults) {
        bResults = WinHttpReceiveResponse(hRequest, nullptr);
        
        if (bResults) {
            DWORD dwSize = 0;
            DWORD dwDownloaded = 0;
            
            do {
                dwSize = 0;
                if (!WinHttpQueryDataAvailable(hRequest, &dwSize)) {
                    break;
                }
                
                if (dwSize == 0) {
                    break;
                }
                
                std::vector<char> buffer(dwSize + 1);
                
                if (WinHttpReadData(hRequest, buffer.data(), dwSize, &dwDownloaded)) {
                    buffer[dwDownloaded] = '\0';
                    response.append(buffer.data(), dwDownloaded);
                }
                
            } while (dwSize > 0);
        }
    }
    
    // Cleanup
    WinHttpCloseHandle(hRequest);
    WinHttpCloseHandle(hConnect);
    WinHttpCloseHandle(hSession);
    
    return response.empty() ? "{}" : response;
}

RecognitionResponse RecognitionClient::ParseResponse(const std::string& jsonResponse) {
    RecognitionResponse response;
    
    try {
        json j = json::parse(jsonResponse);
        
        response.success = j.value("success", false);
        response.confidence = j.value("confidence", 0.0f);
        response.errorMessage = j.value("error", "");
        
        // 新API：场景和状态检测
        if (j.contains("scene")) {
            response.scene = j["scene"];
            response.sceneMatched = j.value("scene_matched", false);
        }
        
        if (j.contains("states")) {
            // 状态列表（新格式）
            auto statesArray = j["states"];
            if (statesArray.is_array()) {
                for (const auto& state : statesArray) {
                    if (state.is_string()) {
                        response.states.push_back(state.get<std::string>());
                    }
                }
            }
            // stateMatched应该从响应中获取，如果响应中没有则根据states是否为空判断
            if (j.contains("state_matched")) {
                response.stateMatched = j["state_matched"];
            } else {
                response.stateMatched = !response.states.empty();
            }
        } else if (j.contains("state")) {
            // 单个状态（旧格式兼容）
            std::string state = j["state"];
            if (!state.empty()) {
                response.states.push_back(state);
            }
            response.stateMatched = j.value("state_matched", false);
        }
        
        // 向后兼容：旧API字段
        if (j.contains("matched")) {
            response.isTavernMode = j["matched"];
            response.sceneMatched = j["matched"];  // 兼容旧逻辑
        }
        
        if (j.contains("scenario")) {
            response.result = j["scenario"];
        }
        
        if (j.contains("result")) {
            response.result = j["result"];
        }
        
        // 额外数据
        if (j.contains("shadow_count")) {
            response.shadowCount = j["shadow_count"];
        }
        
    } catch (const json::exception& e) {
        response.success = false;
        response.errorMessage = std::string("JSON parse error: ") + e.what();
    }
    
    return response;
}

std::vector<unsigned char> RecognitionClient::EncodePNG(const ImageData& image) {
    // Placeholder - would use libpng or similar
    return std::vector<unsigned char>();
}

std::string RecognitionClient::Base64Encode(const std::vector<unsigned char>& data) {
    static const char base64_chars[] = 
        "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
        "abcdefghijklmnopqrstuvwxyz"
        "0123456789+/";
    
    std::string result;
    int i = 0;
    int j = 0;
    unsigned char char_array_3[3];
    unsigned char char_array_4[4];
    
    size_t in_len = data.size();
    const unsigned char* bytes_to_encode = data.data();
    
    while (in_len--) {
        char_array_3[i++] = *(bytes_to_encode++);
        if (i == 3) {
            char_array_4[0] = (char_array_3[0] & 0xfc) >> 2;
            char_array_4[1] = ((char_array_3[0] & 0x03) << 4) + ((char_array_3[1] & 0xf0) >> 4);
            char_array_4[2] = ((char_array_3[1] & 0x0f) << 2) + ((char_array_3[2] & 0xc0) >> 6);
            char_array_4[3] = char_array_3[2] & 0x3f;
            
            for (i = 0; i < 4; i++)
                result += base64_chars[char_array_4[i]];
            i = 0;
        }
    }
    
    if (i) {
        for (j = i; j < 3; j++)
            char_array_3[j] = '\0';
        
        char_array_4[0] = (char_array_3[0] & 0xfc) >> 2;
        char_array_4[1] = ((char_array_3[0] & 0x03) << 4) + ((char_array_3[1] & 0xf0) >> 4);
        char_array_4[2] = ((char_array_3[1] & 0x0f) << 2) + ((char_array_3[2] & 0xc0) >> 6);
        
        for (j = 0; j < i + 1; j++)
            result += base64_chars[char_array_4[j]];
        
        while (i++ < 3)
            result += '=';
    }
    
    return result;
}

