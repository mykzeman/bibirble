#pragma once

#include <wx/wx.h>
#include <wx/scrolwin.h>
#include <functional>

// Mode-select landing screen: Start Daily / Start Random / Settings, a
// Story Mode button, an
// What's New card, an inline how-to-play card, and a live countdown to the
// next Daily, which resets at the player's local midnight. Scrolls
// vertically when the cards don't fit.
class StartScreen : public wxScrolledWindow {
public:
    using Callback = std::function<void()>;

    explicit StartScreen(wxWindow* parent);

    void SetOnStartDaily(Callback cb) { m_onStartDaily = std::move(cb); }
    void SetOnStartRandom(Callback cb) { m_onStartRandom = std::move(cb); }
    void SetOnOpenSettings(Callback cb) { m_onOpenSettings = std::move(cb); }
    void SetOnOpenStory(Callback cb) { m_onOpenStory = std::move(cb); }
    void SetOnOpenMichael(Callback cb) { m_onOpenMichael = std::move(cb); }

private:
    void SetupUi();
    void UpdateCountdown(wxTimerEvent& event);

    wxStaticText* m_countdownText = nullptr;
    wxTimer m_timer;

    Callback m_onStartDaily;
    Callback m_onStartRandom;
    Callback m_onOpenSettings;
    Callback m_onOpenStory;
    Callback m_onOpenMichael;
};
