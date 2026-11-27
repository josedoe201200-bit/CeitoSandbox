#pragma once

#include <Windows.h>
#include <shellapi.h>
#include <memory>
#include <string>
#include <vector>

#include "StorageVirtualizer.h"

class MainWindow {
public:
    bool Create(HINSTANCE instance, int showCommand);
    HWND Handle() const noexcept { return hwnd_; }

private:
    struct Session {
        std::wstring name;
        std::unique_ptr<StorageVirtualizer> storage;
    };

    static LRESULT CALLBACK WindowProc(HWND, UINT, WPARAM, LPARAM);
    LRESULT HandleMessage(UINT, WPARAM, LPARAM);
    void CreateControls();
    void Layout();
    void NewSession();
    void BrowseFiles();
    void DestroyCurrentSession();
    void SelectSession(size_t index);
    void RefreshFiles();
    void AcceptDroppedFiles(HDROP drop);
    void RunSelectedInSandbox();
    void UpdateRunButton();
    void SetStatus(const std::wstring& text);
    void DrawButton(const DRAWITEMSTRUCT& item);
    void DrawFileItem(const DRAWITEMSTRUCT& item);
    void SetPage(bool settings);
    void ApplyTheme();
    void ApplyFonts();
    void LoadPreferences();
    void SavePreferences();
    void SetTheme(int index);
    void SetAnimations(bool enabled);
    void PaintBackground(HDC dc);

    HWND hwnd_{};
    HWND title_{};
    HWND subtitle_{};
    HWND notice_{};
    std::vector<HWND> sessionButtons_;
    HWND browseButton_{};
    HWND newButton_{};
    HWND runButton_{};
    HWND destroyButton_{};
    HWND fileList_{};
    HWND dropHint_{};
    HWND status_{};
    HWND homeNav_{};
    HWND settingsNav_{};
    HWND pageTitle_{};
    HWND pageSubtitle_{};
    HWND securityTitle_{};
    HWND securityDetail_{};
    HWND filesTitle_{};
    HWND filesCount_{};
    HWND settingsCardTitle_{};
    HWND settingsCardDetail_{};
    HWND motionButton_{};
    HWND fontSizeButton_{};
    HWND privacyTitle_{};
    HWND privacyDetail_{};
    std::vector<HWND> themeButtons_;
    std::vector<Session> sessions_;
    HBRUSH panelBrush_{};
    HFONT headingFont_{};
    HFONT bodyFont_{};
    HFONT smallFont_{};
    int themeIndex_{};
    bool animations_{true};
    bool largeText_{};
    bool settingsPage_{};
    unsigned animationPhase_{};
    size_t active_{};
};
