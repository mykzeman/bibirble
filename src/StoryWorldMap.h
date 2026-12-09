#pragma once

#include <wx/wx.h>
#include <wx/graphics.h>
#include <functional>
#include <string>
#include <vector>

// Story Mode's map: the Bible lands (data/story_map.png) filling the whole
// screen, with a pin on every region that has levels. It moves like an online
// map: drag to slide it, scroll the mouse wheel or pinch to zoom, or use the
// buttons drawn on it (+ / -, the arrow pad, and reset), or the arrow keys. A pin's colour shows
// how its levels are going, and clicking one selects that region
// (StoryMapScreen then shows its levels in the brown box over the bottom).
//
// The land around Israel is too crowded for one pin each, so it has a
// close-up: zoomed out, its regions share one magnifier pin, and clicking that
// zooms in until each region has its own pin.
//
// The Main Menu button, the star total, the colour hint and the places nobody
// can pin down (like Eden) are drawn on the map too.
class StoryWorldMap : public wxWindow {
public:
    enum class PinState { Locked, Open, Done };

    struct Pin {
        std::string id;
        wxString name;
        double x = 0;  // percent of the picture's width
        double y = 0;  // percent of the picture's height
        int levels = 0;  // levels shown in this region
        PinState state = PinState::Locked;
        bool inCloseUp = false;
        bool approximate = false;  // only a traditional spot: dashed ring, "(approx.)" label
    };

    struct CloseUp {
        wxString name;
        double x = 0, y = 0, size = 0;  // the zoomed square, in percent of the picture
        double pinX = 0, pinY = 0;      // its pin on the whole map
        bool IsSet() const { return size > 0; }
    };

    // `picture` may be invalid (no map image found): the pins are drawn on a
    // plain background instead.
    StoryWorldMap(wxWindow* parent, const wxImage& picture);

    void SetCloseUp(const CloseUp& closeUp) { m_closeUp = closeUp; Refresh(); }
    // `offMap`: places shown as buttons along the bottom instead of pins.
    void SetPins(std::vector<Pin> pins, std::vector<Pin> offMap, const std::string& selected);
    void SetHud(int totalStars, const wxString& hint);
    void SetOnSelect(std::function<void(const std::string& regionId)> cb) { m_onSelect = std::move(cb); }
    // Clicking the map away from any pin (closes the level box).
    void SetOnEmptyClick(std::function<void()> cb) { m_onEmptyClick = std::move(cb); }
    void SetOnBack(std::function<void()> cb) { m_onBack = std::move(cb); }

    // A child window (the level box) kept along the bottom of the map. Call
    // RelayoutBox() after changing what's in it or showing/hiding it.
    void SetLevelBox(wxWindow* box) { m_box = box; RelayoutBox(); }
    void RelayoutBox();

    // Slides (and zooms, for a close-up pin) so the region's pin shows above
    // the level box. `animate` false jumps there.
    void RevealRegion(const std::string& id, bool animate = true);

private:
    // HitTest() results that aren't pins (pins are their index, 0 and up).
    enum Hit {
        kNone = -1,
        kCloseUpPin = -2,
        kBack = -3,
        kZoomIn = -4,
        kZoomOut = -5,
        kReset = -6,
        kUp = -7,
        kDown = -8,
        kLeft = -9,
        kRight = -10,
        kOffMapBase = -100,  // kOffMapBase - i: off-map place i
    };

    struct Camera {
        double scale = 0;  // screen pixels per picture pixel (0 = not set yet)
        double cx = 0, cy = 0;  // the picture pixel in the middle of the screen
    };

    struct Button {
        int id;
        wxRect rect;
        wxString text;
        bool enabled = true;
    };

    void OnPaint(wxPaintEvent& event);
    void OnSize(wxSizeEvent& event);
    void OnLeftDown(wxMouseEvent& event);
    void OnLeftUp(wxMouseEvent& event);
    void OnDoubleClick(wxMouseEvent& event);
    void OnMotion(wxMouseEvent& event);
    void OnWheel(wxMouseEvent& event);
    void OnKeyDown(wxKeyEvent& event);
    void OnZoomGesture(wxZoomGestureEvent& event);
    void OnAnimTimer(wxTimerEvent& event);
    void OnHoldTimer(wxTimerEvent& event);

    // The picture's size in pixels (a stand-in size when there's no picture).
    double PicW() const;
    double PicH() const;
    // The smallest zoom: the picture just covers the whole window.
    double MinScale() const;
    double MaxScale() const;
    // The zoom where the close-up square fits the window.
    double CloseUpScale() const;
    Camera Clamped(Camera cam) const;
    void SetCamera(const Camera& cam);  // clamps, repaints
    void AnimateTo(const Camera& cam);
    void ZoomAround(double factor, const wxPoint& at, bool animate);
    void Pan(double dxScreen, double dyScreen, bool animate);
    void Step(int hit, double fraction, bool animate);  // an arrow button or key
    bool CanMove(int hit) const;
    void ResetView();
    void EnsureCamera();  // first camera once the window has a size

    wxPoint ToScreen(double xPercent, double yPercent) const;
    bool CloseUpOpen() const;  // zoomed in far enough to show the close-up's own pins
    bool PinVisible(const Pin& pin) const { return CloseUpOpen() || !pin.inCloseUp; }
    int PinRadius() const;
    int UsableBottom() const;  // y above the level box
    std::vector<Button> Buttons() const;  // the controls drawn on the map, where they are now
    int HitTest(const wxPoint& at) const;  // index into m_pins, or a Hit
    void Activate(int hit);  // a click (not a drag) on `hit`
    void StopHold();

    wxImage m_picture;
    wxBitmap m_bitmap;
    wxGraphicsBitmap m_gcBitmap;  // m_bitmap for the graphics context, made once
    std::vector<Pin> m_pins;
    std::vector<Pin> m_offMap;
    std::string m_selected;
    CloseUp m_closeUp;
    int m_totalStars = 0;
    wxString m_hint;
    wxWindow* m_box = nullptr;
    int m_boxTop = -1;  // top of the level box's frame, -1 when it's hidden

    Camera m_cam;
    std::string m_pendingReveal;  // RevealRegion() before the window had a size

    // A press: where, on what, and whether it turned into a drag.
    wxPoint m_pressAt;
    wxPoint m_lastDrag;
    int m_pressHit = kNone;
    bool m_dragging = false;
    int m_hover = kNone;

    wxTimer m_animTimer;
    Camera m_animFrom, m_animTo;
    wxLongLong m_animStart;
    wxTimer m_holdTimer;  // keeps an arrow button moving while it's held
    int m_holdHit = kNone;
    double m_gestureStartScale = 0;

    std::function<void(const std::string&)> m_onSelect;
    std::function<void()> m_onEmptyClick;
    std::function<void()> m_onBack;
};
