#include "card_recognizer.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>

CardRecognizer::CardRecognizer() {
}

void CardRecognizer::LoadCardDatabase(const std::vector<Card>& cards) {
    cardDatabase_ = cards;
}

void CardRecognizer::SetConfig(const RecognitionConfig& config) {
    config_ = config;
}

RecognitionResult CardRecognizer::RecognizeCard(const ImageData& image) {
    RecognitionResult result;
    
    if (!image.IsValid()) {
        return result;
    }
    
    // Step 1: Recognize card name
    if (config_.cardNameRegion.width > 0 && config_.cardNameRegion.height > 0) {
        ImageData nameImage = CropImage(image, config_.cardNameRegion);
        result.cardName = RecognizeCardName(nameImage);
    }
    
    // Step 2: Detect shadow count
    if (config_.shadowCountRegion.width > 0 && config_.shadowCountRegion.height > 0) {
        ImageData shadowImage = CropImage(image, config_.shadowCountRegion);
        result.shadowCount = DetectShadowCount(shadowImage);
        result.gotShadow = (result.shadowCount > 0);
    }
    
    result.success = !result.cardName.empty();
    result.confidence = result.success ? 0.8f : 0.0f;
    
    return result;
}

std::string CardRecognizer::RecognizeCardName(const ImageData& image) {
    if (config_.useOCR) {
        return SimpleOCR(image);
    } else {
        float confidence = 0.0f;
        return MatchCardTemplate(image, confidence);
    }
}

int CardRecognizer::DetectShadowCount(const ImageData& image) {
    return CountEliteIcons(image);
}

void CardRecognizer::AddCardTemplate(const std::string& cardName, const ImageData& templateImage) {
    cardTemplates_[cardName] = templateImage;
}

std::string CardRecognizer::MatchCardTemplate(const ImageData& image, float& confidence) {
    if (cardTemplates_.empty()) {
        confidence = 0.0f;
        return "";
    }
    
    std::string bestMatch;
    float bestScore = 0.0f;
    
    for (const auto& pair : cardTemplates_) {
        float score = CompareImages(image, pair.second);
        if (score > bestScore) {
            bestScore = score;
            bestMatch = pair.first;
        }
    }
    
    confidence = bestScore;
    return (bestScore > 0.7f) ? bestMatch : "";
}

float CardRecognizer::CompareImages(const ImageData& img1, const ImageData& img2) {
    if (img1.width != img2.width || img1.height != img2.height) {
        return 0.0f;
    }
    
    if (img1.pixels.empty() || img2.pixels.empty()) {
        return 0.0f;
    }
    
    // Simple pixel-wise comparison
    size_t totalPixels = img1.width * img1.height;
    size_t matchingPixels = 0;
    
    for (size_t i = 0; i < img1.pixels.size() && i < img2.pixels.size(); i += 4) {
        // Compare RGB values (ignore alpha)
        int diffR = abs(img1.pixels[i] - img2.pixels[i]);
        int diffG = abs(img1.pixels[i+1] - img2.pixels[i+1]);
        int diffB = abs(img1.pixels[i+2] - img2.pixels[i+2]);
        
        if (diffR + diffG + diffB < 50) {  // Tolerance threshold
            matchingPixels++;
        }
    }
    
    return static_cast<float>(matchingPixels) / static_cast<float>(totalPixels);
}

std::string CardRecognizer::SimpleOCR(const ImageData& image) {
    // Placeholder for OCR implementation
    // In a real implementation, you would integrate Tesseract OCR here
    // For now, return empty string
    return "";
}

int CardRecognizer::CountEliteIcons(const ImageData& image) {
    if (!image.IsValid()) {
        return 0;
    }
    
    // Convert to grayscale
    ImageData gray = Grayscale(image);
    
    // Simple approach: count bright spots (assuming elite icons are bright/golden)
    // This is a placeholder - in reality you'd use template matching for the elite icon
    
    int brightPixelCount = 0;
    for (size_t i = 0; i < gray.pixels.size(); i += 4) {
        if (gray.pixels[i] > 200) {  // Bright pixel threshold
            brightPixelCount++;
        }
    }
    
    // Estimate elite count based on bright pixel density
    // This is very naive and should be replaced with proper icon detection
    int estimatedIcons = brightPixelCount / 1000;  // Arbitrary scaling
    
    return (std::min)(estimatedIcons, 20);  // Cap at 20
}

ImageData CardRecognizer::Grayscale(const ImageData& image) {
    ImageData result = image;
    
    for (size_t i = 0; i < result.pixels.size(); i += 4) {
        unsigned char r = result.pixels[i];
        unsigned char g = result.pixels[i + 1];
        unsigned char b = result.pixels[i + 2];
        
        // Standard grayscale conversion
        unsigned char gray = static_cast<unsigned char>(0.299f * r + 0.587f * g + 0.114f * b);
        
        result.pixels[i] = gray;
        result.pixels[i + 1] = gray;
        result.pixels[i + 2] = gray;
    }
    
    return result;
}

ImageData CardRecognizer::Threshold(const ImageData& image, int threshold) {
    ImageData result = image;
    
    for (size_t i = 0; i < result.pixels.size(); i += 4) {
        unsigned char value = result.pixels[i];
        unsigned char newValue = (value > threshold) ? 255 : 0;
        
        result.pixels[i] = newValue;
        result.pixels[i + 1] = newValue;
        result.pixels[i + 2] = newValue;
    }
    
    return result;
}

ImageData CardRecognizer::CropImage(const ImageData& image, const ScreenRegion& region) {
    ImageData result;
    
    if (!image.IsValid()) {
        return result;
    }
    
    // Validate region
    if (region.x < 0 || region.y < 0 || 
        region.x + region.width > image.width ||
        region.y + region.height > image.height) {
        return result;
    }
    
    result.width = region.width;
    result.height = region.height;
    result.pixels.resize(region.width * region.height * 4);
    
    // Copy pixels
    for (int y = 0; y < region.height; ++y) {
        for (int x = 0; x < region.width; ++x) {
            int srcIdx = ((region.y + y) * image.width + (region.x + x)) * 4;
            int dstIdx = (y * region.width + x) * 4;
            
            result.pixels[dstIdx] = image.pixels[srcIdx];
            result.pixels[dstIdx + 1] = image.pixels[srcIdx + 1];
            result.pixels[dstIdx + 2] = image.pixels[srcIdx + 2];
            result.pixels[dstIdx + 3] = image.pixels[srcIdx + 3];
        }
    }
    
    return result;
}

