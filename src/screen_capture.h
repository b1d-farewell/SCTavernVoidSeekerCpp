#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <Windows.h>
#include <vector>
#include <string>

struct ScreenRegion {
    int x;
    int y;
    int width;
    int height;
    
    ScreenRegion() : x(0), y(0), width(0), height(0) {}
    ScreenRegion(int x_, int y_, int w, int h) : x(x_), y(y_), width(w), height(h) {}
};

struct ImageData {
    int width;
    int height;
    std::vector<unsigned char> pixels; // RGBA format
    
    ImageData() : width(0), height(0) {}
    bool IsValid() const { return width > 0 && height > 0 && !pixels.empty(); }
};

class ScreenCapture {
public:
    ScreenCapture();
    ~ScreenCapture();
    
    // Capture entire screen
    ImageData CaptureScreen();
    
    // Capture the monitor that contains the specified window
    ImageData CaptureWindowMonitor(HWND hwnd);
    
    // Capture specific region
    ImageData CaptureRegion(const ScreenRegion& region);
    
    // Capture window by title
    ImageData CaptureWindow(const std::string& windowTitle);
    
    // Find window by title
    static HWND FindWindowByTitle(const std::string& title);
    
    // Get window rectangle (entire window including title bar)
    static bool GetWindowRegion(HWND hwnd, ScreenRegion& region);
    
    // Get client rectangle (content area only, excluding title bar)
    static bool GetClientRegion(HWND hwnd, ScreenRegion& region);
    
    // Save image to file (for debugging)
    static bool SaveToFile(const ImageData& image, const std::string& filename);
    
private:
    HDC screenDC_;
    HDC memoryDC_;
    HBITMAP bitmap_;
    
    void Cleanup();
    ImageData CaptureFromDC(HDC sourceDC, int x, int y, int width, int height);
};

