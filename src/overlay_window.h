#pragma once
#include "imgui.h"
#include "card_logic.h"
#include "screen_capture.h"
#include "card_recognizer.h"
#include "game_detector.h"
#include "recognition_client.h"
#include <string>
#include <vector>

class OverlayWindow {
public:
    OverlayWindow();
    
    void Render(CardGame& game);
    
    // Settings
    void SetOpacity(float opacity) { opacity_ = opacity; }
    float GetOpacity() const { return opacity_; }

private:
    void RenderGameDetectionPanel();
    void RenderPackSelection(CardGame& game);
    void RenderGuessPanel(CardGame& game);
    void RenderHistoryTable(CardGame& game);
    void RenderCandidatesPanel(CardGame& game);
    
    void RenderRaceButtons(CardGame& game);
    void RenderLevelButtons(CardGame& game);
    void RenderCardButtons(CardGame& game);
    
    ImVec4 GetRaceColor(Race race) const;
    
    float opacity_;
    
    // UI State
    std::string selectedRace_;
    int selectedLevel_;
    std::string selectedCardId_;
    bool gotShadow_;
    
    // Pack toggles
    bool packCore_;
    bool pack1_, pack2_, pack3_, pack4_, pack5_, pack6_, pack7_, pack8_;
    
    // Game detection
    GameDetector gameDetector_;
    RecognitionClient recognitionClient_;
    
    // Auto recognition
    void RenderAutoRecognitionPanel(CardGame& game);
    bool autoRecognitionEnabled_;
    bool autoDetectTavern_;
    ScreenCapture screenCapture_;
    CardRecognizer cardRecognizer_;
    ScreenRegion recognitionRegion_;
    
    // Manual detection
    void PerformManualDetection();
    ImageData CaptureGameWindow();
    
    // Status display
    std::string statusMessage_;
};
