#include "screen_capture.h"
#include "logger.h"
#include <gdiplus.h>
#include <algorithm>
#include <stdio.h>

#pragma comment(lib, "gdiplus.lib")

ScreenCapture::ScreenCapture() 
    : screenDC_(nullptr), memoryDC_(nullptr), bitmap_(nullptr) {
}

ScreenCapture::~ScreenCapture() {
    Cleanup();
}

void ScreenCapture::Cleanup() {
    if (bitmap_) {
        DeleteObject(bitmap_);
        bitmap_ = nullptr;
    }
    if (memoryDC_) {
        DeleteDC(memoryDC_);
        memoryDC_ = nullptr;
    }
    if (screenDC_) {
        ReleaseDC(nullptr, screenDC_);
        screenDC_ = nullptr;
    }
}

ImageData ScreenCapture::CaptureScreen() {
    // 使用虚拟屏幕尺寸（所有显示器的组合）
    int x = GetSystemMetrics(SM_XVIRTUALSCREEN);
    int y = GetSystemMetrics(SM_YVIRTUALSCREEN);
    int width = GetSystemMetrics(SM_CXVIRTUALSCREEN);
    int height = GetSystemMetrics(SM_CYVIRTUALSCREEN);
    
    // 如果虚拟屏幕尺寸无效，回退到主显示器
    if (width <= 0 || height <= 0) {
        width = GetSystemMetrics(SM_CXSCREEN);
        height = GetSystemMetrics(SM_CYSCREEN);
        x = 0;
        y = 0;
    }
    
    HDC screenDC = GetDC(nullptr);
    ImageData result = CaptureFromDC(screenDC, x, y, width, height);
    ReleaseDC(nullptr, screenDC);
    
    return result;
}

ImageData ScreenCapture::CaptureWindowMonitor(HWND hwnd) {
    if (!hwnd) {
        return CaptureScreen(); // 回退到全屏捕获
    }
    
    // 获取窗口所在的显示器
    HMONITOR monitor = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
    if (!monitor) {
        return CaptureScreen(); // 回退到全屏捕获
    }
    
    MONITORINFO monitorInfo;
    monitorInfo.cbSize = sizeof(MONITORINFO);
    if (!GetMonitorInfo(monitor, &monitorInfo)) {
        return CaptureScreen(); // 回退到全屏捕获
    }
    
    // 调试：输出显示器信息
    int monitorWidth = monitorInfo.rcMonitor.right - monitorInfo.rcMonitor.left;
    int monitorHeight = monitorInfo.rcMonitor.bottom - monitorInfo.rcMonitor.top;
    
    Logger::Log("[DEBUG] CaptureWindowMonitor: 显示器区域 left=%d, top=%d, width=%d, height=%d",
           monitorInfo.rcMonitor.left, monitorInfo.rcMonitor.top, monitorWidth, monitorHeight);
    
    // 获取主显示器的尺寸用于对比
    int primaryWidth = GetSystemMetrics(SM_CXSCREEN);
    int primaryHeight = GetSystemMetrics(SM_CYSCREEN);
    Logger::Log("[DEBUG] CaptureWindowMonitor: 主显示器尺寸 width=%d, height=%d", primaryWidth, primaryHeight);
    
    // 如果游戏窗口所在的显示器尺寸和主显示器不同，或者尺寸看起来不对（比如太小）
    // 直接使用主显示器的全屏尺寸
    if (monitorWidth < primaryWidth || monitorHeight < primaryHeight || 
        (monitorWidth == 1707 && monitorHeight == 960 && primaryWidth > 1707)) {
        Logger::Log("[DEBUG] CaptureWindowMonitor: 使用主显示器全屏尺寸");
        ScreenRegion primaryRegion(0, 0, primaryWidth, primaryHeight);
        return CaptureRegion(primaryRegion);
    }
    
    // 捕获该显示器的全屏内容
    ScreenRegion monitorRegion(
        monitorInfo.rcMonitor.left,
        monitorInfo.rcMonitor.top,
        monitorWidth,
        monitorHeight
    );
    
    ImageData result = CaptureRegion(monitorRegion);
    
    // 如果捕获的尺寸和显示器尺寸不匹配，说明可能有问题
    // 这种情况下，尝试使用主显示器全屏
    if (result.IsValid() && (result.width != monitorWidth || result.height != monitorHeight)) {
        Logger::Log("[DEBUG] CaptureWindowMonitor: 捕获尺寸不匹配，使用主显示器全屏");
        ScreenRegion primaryRegion(0, 0, primaryWidth, primaryHeight);
        return CaptureRegion(primaryRegion);
    }
    
    return result;
}

ImageData ScreenCapture::CaptureRegion(const ScreenRegion& region) {
    HDC screenDC = GetDC(nullptr);
    ImageData result = CaptureFromDC(screenDC, region.x, region.y, region.width, region.height);
    ReleaseDC(nullptr, screenDC);
    
    return result;
}

ImageData ScreenCapture::CaptureWindow(const std::string& windowTitle) {
    HWND hwnd = FindWindowByTitle(windowTitle);
    if (!hwnd) {
        return ImageData();
    }
    
    ScreenRegion windowRegion;
    if (!GetWindowRegion(hwnd, windowRegion)) {
        return ImageData();
    }
    
    return ScreenCapture::CaptureRegion(windowRegion);
}

ImageData ScreenCapture::CaptureFromDC(HDC sourceDC, int x, int y, int width, int height) {
    ImageData result;
    
    if (width <= 0 || height <= 0) {
        return result;
    }
    
    // Create compatible DC and bitmap
    HDC memDC = CreateCompatibleDC(sourceDC);
    HBITMAP bitmap = CreateCompatibleBitmap(sourceDC, width, height);
    HBITMAP oldBitmap = (HBITMAP)SelectObject(memDC, bitmap);
    
    // Copy bits
    BitBlt(memDC, 0, 0, width, height, sourceDC, x, y, SRCCOPY);
    
    // Get bitmap data using GetDIBits
    // Prepare BITMAPINFO structure for 32-bit RGB (BGRA format)
    BITMAPINFO bmi = {};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = width;
    bmi.bmiHeader.biHeight = -height; // Negative for top-down DIB
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32; // 32 bits per pixel (BGRA)
    bmi.bmiHeader.biCompression = BI_RGB;
    bmi.bmiHeader.biSizeImage = width * height * 4; // Explicitly set image size
    
    result.width = width;
    result.height = height;
    result.pixels.resize(width * height * 4);
    
    // GetDIBits: first call with NULL buffer to get the format info
    // This ensures GetDIBits fills in the BITMAPINFO structure correctly
    int scanLines1 = GetDIBits(memDC, bitmap, 0, 0, NULL, &bmi, DIB_RGB_COLORS);
    
    // Second call to actually get the bitmap bits
    int scanLines2 = GetDIBits(memDC, bitmap, 0, height, result.pixels.data(), &bmi, DIB_RGB_COLORS);
    
    // Debug output
    Logger::Log("[DEBUG] CaptureFromDC: width=%d, height=%d, scanLines1=%d, scanLines2=%d", 
           width, height, scanLines1, scanLines2);
    
    // Verify we got all scan lines
    if (scanLines2 == 0 || scanLines2 != height) {
        Logger::Log("[WARNING] GetDIBits returned incomplete data: expected %d lines, got %d", height, scanLines2);
        // GetDIBits failed - try alternative approach using GetBitmapBits
        // This is more reliable for compatible bitmaps
        BITMAP bmp;
        if (GetObject(bitmap, sizeof(BITMAP), &bmp) != 0) {
            // Calculate the actual size needed (accounting for row padding)
            int rowBytes = ((bmp.bmWidth * bmp.bmBitsPixel + 31) / 32) * 4; // Row alignment to 4 bytes
            size_t totalBytes = rowBytes * bmp.bmHeight;
            
            result.pixels.clear();
            result.pixels.resize(totalBytes);
            
            // Use GetBitmapBits for compatible bitmaps (more reliable)
            long bytesCopied = GetBitmapBits(bitmap, totalBytes, result.pixels.data());
            
            if (bytesCopied > 0 && bytesCopied == totalBytes) {
                // Convert from row-aligned format to packed format
                // GetBitmapBits returns data with row padding, we need to remove it
                std::vector<unsigned char> packed(width * height * 4);
                for (int row = 0; row < height; ++row) {
                    memcpy(&packed[row * width * 4], 
                           &result.pixels[row * rowBytes], 
                           width * 4);
                }
                result.pixels = packed;
            } else {
                // Fallback: clear and return empty
                result.width = 0;
                result.height = 0;
                result.pixels.clear();
                SelectObject(memDC, oldBitmap);
                DeleteObject(bitmap);
                DeleteDC(memDC);
                return result;
            }
        } else {
            // GetObject failed
            result.width = 0;
            result.height = 0;
            result.pixels.clear();
            SelectObject(memDC, oldBitmap);
            DeleteObject(bitmap);
            DeleteDC(memDC);
            return result;
        }
    }
    
    // Cleanup
    SelectObject(memDC, oldBitmap);
    DeleteObject(bitmap);
    DeleteDC(memDC);
    
    return result;
}

HWND ScreenCapture::FindWindowByTitle(const std::string& title) {
    std::wstring wTitle(title.begin(), title.end());
    return ::FindWindowW(nullptr, wTitle.c_str());
}

bool ScreenCapture::GetWindowRegion(HWND hwnd, ScreenRegion& region) {
    RECT rect;
    if (!::GetWindowRect(hwnd, &rect)) {
        return false;
    }
    
    region.x = rect.left;
    region.y = rect.top;
    region.width = rect.right - rect.left;
    region.height = rect.bottom - rect.top;
    
    return true;
}

bool ScreenCapture::GetClientRegion(HWND hwnd, ScreenRegion& region) {
    RECT clientRect;
    if (!::GetClientRect(hwnd, &clientRect)) {
        return false;
    }
    
    // GetClientRect returns coordinates relative to client area (0,0)
    // We need to convert to screen coordinates
    POINT topLeft = { clientRect.left, clientRect.top };
    POINT bottomRight = { clientRect.right, clientRect.bottom };
    
    if (!::ClientToScreen(hwnd, &topLeft) || !::ClientToScreen(hwnd, &bottomRight)) {
        return false;
    }
    
    region.x = topLeft.x;
    region.y = topLeft.y;
    region.width = bottomRight.x - topLeft.x;
    region.height = bottomRight.y - topLeft.y;
    
    return true;
}

bool ScreenCapture::SaveToFile(const ImageData& image, const std::string& filename) {
    if (!image.IsValid()) {
        return false;
    }
    
    // Initialize GDI+
    Gdiplus::GdiplusStartupInput gdiplusStartupInput;
    ULONG_PTR gdiplusToken;
    Gdiplus::Status startupStatus = Gdiplus::GdiplusStartup(&gdiplusToken, &gdiplusStartupInput, nullptr);
    
    if (startupStatus != Gdiplus::Ok) {
        return false;
    }
    
    bool success = false;
    
    try {
        // Create bitmap
        Gdiplus::Bitmap* bitmap = new Gdiplus::Bitmap(image.width, image.height, PixelFormat32bppARGB);
        
        if (bitmap) {
            // Copy pixel data
            Gdiplus::BitmapData bitmapData;
            Gdiplus::Rect rect(0, 0, image.width, image.height);
            
            if (bitmap->LockBits(&rect, Gdiplus::ImageLockModeWrite, PixelFormat32bppARGB, &bitmapData) == Gdiplus::Ok) {
                // Copy with bounds checking
                size_t bytesToCopy = (std::min)(image.pixels.size(), static_cast<size_t>(bitmapData.Stride * image.height));
                memcpy(bitmapData.Scan0, image.pixels.data(), bytesToCopy);
                
                bitmap->UnlockBits(&bitmapData);
                
                // Get PNG encoder CLSID
                CLSID pngClsid;
                UINT num = 0;
                UINT size = 0;
                Gdiplus::GetImageEncodersSize(&num, &size);
                
                if (size > 0) {
                    Gdiplus::ImageCodecInfo* pImageCodecInfo = (Gdiplus::ImageCodecInfo*)(malloc(size));
                    if (pImageCodecInfo) {
                        Gdiplus::GetImageEncoders(num, size, pImageCodecInfo);
                        
                        bool found = false;
                        for (UINT i = 0; i < num; ++i) {
                            if (wcscmp(pImageCodecInfo[i].MimeType, L"image/png") == 0) {
                                pngClsid = pImageCodecInfo[i].Clsid;
                                found = true;
                                break;
                            }
                        }
                        
                        free(pImageCodecInfo);
                        
                        if (found) {
                            // Convert filename to wide string
                            std::wstring wFilename(filename.begin(), filename.end());
                            
                            Gdiplus::Status status = bitmap->Save(wFilename.c_str(), &pngClsid, nullptr);
                            success = (status == Gdiplus::Ok);
                        }
                    }
                }
            }
            
            delete bitmap;
        }
    }
    catch (...) {
        // Catch any exceptions to prevent crash
        success = false;
    }
    
    Gdiplus::GdiplusShutdown(gdiplusToken);
    
    return success;
}

