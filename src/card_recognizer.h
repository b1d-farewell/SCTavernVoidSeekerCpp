#pragma once
#include "screen_capture.h"
#include "card_logic.h"
#include <string>
#include <vector>
#include <map>

struct RecognitionResult {
    bool success;
    std::string cardName;
    bool gotShadow;
    int shadowCount;
    float confidence;
    
    RecognitionResult() : success(false), gotShadow(false), shadowCount(0), confidence(0.0f) {}
};

struct RecognitionConfig {
    ScreenRegion cardNameRegion;     // Region where card name appears
    ScreenRegion shadowCountRegion;  // Region where shadow count appears
    
    int shadowDetectThreshold;        // Pixel threshold for shadow detection
    bool useOCR;                      // Use OCR for card name recognition
    
    RecognitionConfig() : shadowDetectThreshold(128), useOCR(false) {}
};

class CardRecognizer {
public:
    CardRecognizer();
    
    // Initialize with card database
    void LoadCardDatabase(const std::vector<Card>& cards);
    
    // Configure recognition regions
    void SetConfig(const RecognitionConfig& config);
    const RecognitionConfig& GetConfig() const { return config_; }
    
    // Main recognition function
    RecognitionResult RecognizeCard(const ImageData& image);
    
    // Helper functions
    std::string RecognizeCardName(const ImageData& image);
    int DetectShadowCount(const ImageData& image);
    
    // Template matching (for card names)
    void AddCardTemplate(const std::string& cardName, const ImageData& templateImage);
    std::string MatchCardTemplate(const ImageData& image, float& confidence);
    
    // Simple OCR (for numbers/text)
    static std::string SimpleOCR(const ImageData& image);
    
    // Shadow detection (count elite unit icons)
    static int CountEliteIcons(const ImageData& image);
    
    // Image processing utilities
    static ImageData Grayscale(const ImageData& image);
    static ImageData Threshold(const ImageData& image, int threshold);
    static ImageData CropImage(const ImageData& image, const ScreenRegion& region);
    
private:
    RecognitionConfig config_;
    std::vector<Card> cardDatabase_;
    std::map<std::string, ImageData> cardTemplates_;
    
    // Template matching helper
    float CompareImages(const ImageData& img1, const ImageData& img2);
};

