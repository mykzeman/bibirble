#include "StoryWorldMap.h"
#include "Theme.h"

#include <wx/dcbuffer.h>

#include <algorithm>
#include <cmath>
#include <memory>

namespace {
// The map picture's size when there's no picture.
constexpr double kDefaultWidth = 1400.0;
constexpr double kDefaultHeight = 752.0;
const char* kMagnifier = "\xF0\x9F\x94\x8D";  // 🔍
constexpr int kAnimMs = 220;    // how long a slide or zoom takes
constexpr int kDragSlop = 5;    // pixels a press may move and still be a click
constexpr int kMargin = 10;     // controls' distance from the edge
constexpr int kBoxMargin = 8;   // the level box's distance from the edge
constexpr int kBoxFrame = 6;    // the brown frame drawn round the level box

wxColour PinColour(StoryWorldMap::PinState state) {
    switch (state) {
        case StoryWorldMap::PinState::Done: return wxColour(222, 170, 20);   // gold: every level passed
        case StoryWorldMap::PinState::Open: return Theme::Accent();          // levels to play
        case StoryWorldMap::PinState::Locked:
        default: return wxColour(150, 150, 150);                             // nothing unlocked yet
    }
}

const wxColour kInk(40, 30, 20);

wxFont BoldFont(int size) {
    return wxFont(size, wxFONTFAMILY_DEFAULT, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_BOLD);
}

bool IsArrow(int hit) {
    return hit <= -7 && hit >= -10;  // kUp, kDown, kLeft, kRight
}

// A five-pointed star centred on (cx, cy), drawn as a shape so it shows on
// every system (not every font has ★).
wxGraphicsPath StarPath(wxGraphicsContext& gc, double cx, double cy, double r) {
    wxGraphicsPath path = gc.CreatePath();
    for (int i = 0; i < 10; ++i) {
        const double rad = (i % 2 == 0) ? r : r * 0.45;
        const double a = -M_PI / 2 + i * M_PI / 5;
        if (i == 0) path.MoveToPoint(cx + rad * std::cos(a), cy + rad * std::sin(a));
        else path.AddLineToPoint(cx + rad * std::cos(a), cy + rad * std::sin(a));
    }
    path.CloseSubpath();
    return path;
}

// Splits `text` into lines no wider than `width` (the graphics context's font
// must already be set).
std::vector<wxString> WrapLines(wxGraphicsContext& gc, const wxString& text, double width) {
    std::vector<wxString> lines;
    wxString line;
    for (const wxString& word : wxSplit(text, ' ')) {
        const wxString tryLine = line.empty() ? word : line + " " + word;
        double tw, th;
        gc.GetTextExtent(tryLine, &tw, &th);
        if (tw > width && !line.empty()) {
            lines.push_back(line);
            line = word;
        } else {
            line = tryLine;
        }
    }
    if (!line.empty()) lines.push_back(line);
    return lines;
}
}  // namespace

StoryWorldMap::StoryWorldMap(wxWindow* parent, const wxImage& picture)
    : wxWindow(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxFULL_REPAINT_ON_RESIZE | wxWANTS_CHARS),
      m_picture(picture), m_animTimer(this), m_holdTimer(this) {
    SetBackgroundStyle(wxBG_STYLE_PAINT);
    SetMinSize(wxSize(200, 200));
    if (m_picture.IsOk()) m_bitmap = wxBitmap(m_picture);
    Bind(wxEVT_PAINT, &StoryWorldMap::OnPaint, this);
    Bind(wxEVT_SIZE, &StoryWorldMap::OnSize, this);
    Bind(wxEVT_LEFT_DOWN, &StoryWorldMap::OnLeftDown, this);
    Bind(wxEVT_LEFT_UP, &StoryWorldMap::OnLeftUp, this);
    Bind(wxEVT_LEFT_DCLICK, &StoryWorldMap::OnDoubleClick, this);
    Bind(wxEVT_MOTION, &StoryWorldMap::OnMotion, this);
    Bind(wxEVT_MOUSEWHEEL, &StoryWorldMap::OnWheel, this);
    Bind(wxEVT_KEY_DOWN, &StoryWorldMap::OnKeyDown, this);
    Bind(wxEVT_TIMER, &StoryWorldMap::OnAnimTimer, this, m_animTimer.GetId());
    Bind(wxEVT_TIMER, &StoryWorldMap::OnHoldTimer, this, m_holdTimer.GetId());
    Bind(wxEVT_MOUSE_CAPTURE_LOST, [this](wxMouseCaptureLostEvent&) {
        StopHold();
        m_dragging = false;
        m_pressHit = kNone;
    });
    Bind(wxEVT_LEAVE_WINDOW, [this](wxMouseEvent&) {
        if (m_hover != kNone && !HasCapture()) {
            m_hover = kNone;
            Refresh();
        }
    });
    // Pinch to zoom on a touch screen (one-finger drags arrive as the mouse).
    EnableTouchEvents(wxTOUCH_ZOOM_GESTURE);
    Bind(wxEVT_GESTURE_ZOOM, &StoryWorldMap::OnZoomGesture, this);
}

void StoryWorldMap::SetPins(std::vector<Pin> pins, std::vector<Pin> offMap, const std::string& selected) {
    m_pins = std::move(pins);
    m_offMap = std::move(offMap);
    m_selected = selected;
    m_hover = kNone;
    Refresh();
}

void StoryWorldMap::SetHud(int totalStars, const wxString& hint) {
    m_totalStars = totalStars;
    m_hint = hint;
    Refresh();
}

// ---- The camera ----------------------------------------------------------

double StoryWorldMap::PicW() const { return m_picture.IsOk() ? m_picture.GetWidth() : kDefaultWidth; }
double StoryWorldMap::PicH() const { return m_picture.IsOk() ? m_picture.GetHeight() : kDefaultHeight; }

double StoryWorldMap::MinScale() const {
    const wxSize size = GetClientSize();
    return std::max({size.x / PicW(), size.y / PicH(), 0.01});
}

double StoryWorldMap::CloseUpScale() const {
    if (!m_closeUp.IsSet()) return MinScale();
    const wxSize size = GetClientSize();
    const double w = PicW() * m_closeUp.size / 100, h = PicH() * m_closeUp.size / 100;
    return std::max(MinScale(), std::min(size.x / w, size.y / h));
}

double StoryWorldMap::MaxScale() const {
    return std::max(MinScale() * 8, CloseUpScale() * 3);
}

StoryWorldMap::Camera StoryWorldMap::Clamped(Camera cam) const {
    const wxSize size = GetClientSize();
    cam.scale = std::clamp(cam.scale, MinScale(), MaxScale());
    const double halfW = size.x / 2.0 / cam.scale, halfH = size.y / 2.0 / cam.scale;
    // The level box covers the bottom, so the map may slide up that far more
    // to show its southern edge above the box.
    const double extra = (size.y - UsableBottom()) / cam.scale;
    cam.cx = std::clamp(cam.cx, halfW, std::max(halfW, PicW() - halfW));
    cam.cy = std::clamp(cam.cy, halfH, std::max(halfH, PicH() - halfH + extra));
    return cam;
}

void StoryWorldMap::SetCamera(const Camera& cam) {
    m_cam = Clamped(cam);
    Refresh();
}

void StoryWorldMap::AnimateTo(const Camera& cam) {
    m_animFrom = m_cam;
    m_animTo = Clamped(cam);
    m_animStart = wxGetLocalTimeMillis();
    if (!m_animTimer.IsRunning()) m_animTimer.Start(15);
}

void StoryWorldMap::OnAnimTimer(wxTimerEvent&) {
    const double t = std::min(1.0, (wxGetLocalTimeMillis() - m_animStart).ToDouble() / kAnimMs);
    const double e = 1 - std::pow(1 - t, 3);  // ease out
    Camera cam;
    cam.scale = std::exp(std::log(m_animFrom.scale) + (std::log(m_animTo.scale) - std::log(m_animFrom.scale)) * e);
    cam.cx = m_animFrom.cx + (m_animTo.cx - m_animFrom.cx) * e;
    cam.cy = m_animFrom.cy + (m_animTo.cy - m_animFrom.cy) * e;
    SetCamera(cam);
    if (t >= 1) m_animTimer.Stop();
}

void StoryWorldMap::ZoomAround(double factor, const wxPoint& at, bool animate) {
    const wxSize size = GetClientSize();
    const Camera base = m_animTimer.IsRunning() ? m_animTo : m_cam;
    Camera cam = base;
    cam.scale = std::clamp(base.scale * factor, MinScale(), MaxScale());
    // Keep the picture point under `at` where it is.
    const double px = base.cx + (at.x - size.x / 2.0) / base.scale;
    const double py = base.cy + (at.y - size.y / 2.0) / base.scale;
    cam.cx = px - (at.x - size.x / 2.0) / cam.scale;
    cam.cy = py - (at.y - size.y / 2.0) / cam.scale;
    if (animate) {
        AnimateTo(cam);
    } else {
        m_animTimer.Stop();
        SetCamera(cam);
    }
}

void StoryWorldMap::Pan(double dxScreen, double dyScreen, bool animate) {
    const Camera base = m_animTimer.IsRunning() ? m_animTo : m_cam;
    Camera cam = base;
    cam.cx += dxScreen / base.scale;
    cam.cy += dyScreen / base.scale;
    if (animate) {
        AnimateTo(cam);
    } else {
        m_animTimer.Stop();
        SetCamera(cam);
    }
}

void StoryWorldMap::Step(int hit, double fraction, bool animate) {
    const wxSize size = GetClientSize();
    const double dx = size.x * fraction, dy = UsableBottom() * fraction;
    switch (hit) {
        case kUp: Pan(0, -dy, animate); break;
        case kDown: Pan(0, dy, animate); break;
        case kLeft: Pan(-dx, 0, animate); break;
        case kRight: Pan(dx, 0, animate); break;
        default: break;
    }
}

bool StoryWorldMap::CanMove(int hit) const {
    Camera moved = m_cam;
    const double nudge = 1.0 / m_cam.scale;
    if (hit == kUp) moved.cy -= nudge;
    if (hit == kDown) moved.cy += nudge;
    if (hit == kLeft) moved.cx -= nudge;
    if (hit == kRight) moved.cx += nudge;
    moved = Clamped(moved);
    return std::abs(moved.cx - m_cam.cx) > 1e-6 || std::abs(moved.cy - m_cam.cy) > 1e-6;
}

void StoryWorldMap::ResetView() {
    Camera cam;
    cam.scale = MinScale();
    cam.cx = PicW() / 2;
    cam.cy = PicH() / 2;
    AnimateTo(cam);
}

void StoryWorldMap::EnsureCamera() {
    if (m_cam.scale > 0) return;
    const wxSize size = GetClientSize();
    if (size.x <= 0 || size.y <= 0) return;
    m_cam.scale = MinScale();
    m_cam.cx = PicW() / 2;
    m_cam.cy = PicH() / 2;
    m_cam = Clamped(m_cam);
    if (!m_pendingReveal.empty()) {
        const std::string id = m_pendingReveal;
        m_pendingReveal.clear();
        RevealRegion(id, false);
    }
}

void StoryWorldMap::RevealRegion(const std::string& id, bool animate) {
    const wxSize size = GetClientSize();
    if (m_cam.scale <= 0 || size.x <= 0) {
        m_pendingReveal = id;
        EnsureCamera();
        return;
    }
    auto it = std::find_if(m_pins.begin(), m_pins.end(), [&](const Pin& p) { return p.id == id; });
    if (it == m_pins.end()) return;  // an off-map place: nothing to show

    Camera target = m_animTimer.IsRunning() ? m_animTo : m_cam;
    if (it->inCloseUp && m_closeUp.IsSet() && target.scale < CloseUpScale() * 0.85) {
        target.scale = CloseUpScale();
    }
    // Where the pin would be, and the space it should be in: under the
    // Main Menu bar and hint, above the level box.
    const double px = PicW() * it->x / 100, py = PicH() * it->y / 100;
    const double sx = size.x / 2.0 + (px - target.cx) * target.scale;
    const double sy = size.y / 2.0 + (py - target.cy) * target.scale;
    const int top = FromDIP(90), bottom = UsableBottom() - FromDIP(30);
    const bool fits = sx >= FromDIP(30) && sx <= size.x - FromDIP(30) && sy >= top && sy <= bottom;
    if (fits && target.scale == (m_animTimer.IsRunning() ? m_animTo : m_cam).scale) return;
    if (!fits) {
        const double wantY = bottom > top ? (top + bottom) / 2.0 : size.y / 2.0;
        target.cx = px;
        target.cy = py - (wantY - size.y / 2.0) / target.scale;
    }
    if (animate) {
        AnimateTo(target);
    } else {
        m_animTimer.Stop();
        SetCamera(target);
    }
}

wxPoint StoryWorldMap::ToScreen(double x, double y) const {
    const wxSize size = GetClientSize();
    const double px = PicW() * x / 100, py = PicH() * y / 100;
    return wxPoint(static_cast<int>(std::lround(size.x / 2.0 + (px - m_cam.cx) * m_cam.scale)),
                   static_cast<int>(std::lround(size.y / 2.0 + (py - m_cam.cy) * m_cam.scale)));
}

bool StoryWorldMap::CloseUpOpen() const {
    return m_closeUp.IsSet() && m_cam.scale >= CloseUpScale() * 0.85;
}

int StoryWorldMap::PinRadius() const {
    // Big enough to tap, and a little bigger as you zoom in.
    const double zoom = m_cam.scale > 0 ? m_cam.scale / MinScale() : 1;
    return std::clamp(static_cast<int>(std::lround(9 * std::pow(zoom, 0.3))), 9, 15);
}

// ---- The level box -------------------------------------------------------

int StoryWorldMap::UsableBottom() const {
    return m_boxTop >= 0 ? m_boxTop : GetClientSize().y;
}

void StoryWorldMap::RelayoutBox() {
    const wxSize size = GetClientSize();
    if (!m_box || !m_box->IsShown() || size.x <= 0 || size.y <= 0) {
        m_boxTop = -1;
        Refresh();
        return;
    }
    const int width = size.x - 2 * kBoxMargin;
    // Lay it out at its width first, so wrapped text knows how tall it is.
    m_box->SetSize(kBoxMargin, m_box->GetPosition().y, width, std::max(50, m_box->GetSize().y));
    m_box->Layout();
    int want = m_box->GetSizer() ? m_box->GetSizer()->CalcMin().y : m_box->GetBestSize().y;
    // No more than about half the screen, so the map stays in view; it
    // scrolls inside itself when there are more levels.
    const int cap = std::max(FromDIP(140), size.y * 45 / 100);
    const int height = std::min(want, cap);
    const int top = size.y - kBoxMargin - height;
    m_box->SetSize(kBoxMargin, top, width, height);
    if (auto* scrolled = dynamic_cast<wxScrolledWindow*>(m_box)) scrolled->FitInside();
    m_box->Layout();
    m_boxTop = top - kBoxFrame;
    m_cam = m_cam.scale > 0 ? Clamped(m_cam) : m_cam;
    Refresh();
}

// ---- Controls drawn on the map -------------------------------------------

std::vector<StoryWorldMap::Button> StoryWorldMap::Buttons() const {
    std::vector<Button> out;
    const wxSize size = GetClientSize();
    const int m = FromDIP(kMargin);
    out.push_back({kBack, wxRect(m, m, FromDIP(120), FromDIP(34)), "Main Menu"});

    // The arrow pad, bottom right: + and - in its right-hand corners.
    // Smaller buttons when the level box leaves only a little map showing.
    const bool roomy = UsableBottom() >= FromDIP(380);
    const int cell = FromDIP(roomy ? 34 : 28), gap = FromDIP(4);
    const int pad = 3 * cell + 2 * gap;
    const int x0 = size.x - m - pad, y0 = UsableBottom() - m - pad;
    auto at = [&](int col, int row) { return wxRect(x0 + col * (cell + gap), y0 + row * (cell + gap), cell, cell); };
    out.push_back({kUp, at(1, 0), "", CanMove(kUp)});
    out.push_back({kLeft, at(0, 1), "", CanMove(kLeft)});
    out.push_back({kReset, at(1, 1), ""});
    out.push_back({kRight, at(2, 1), "", CanMove(kRight)});
    out.push_back({kDown, at(1, 2), "", CanMove(kDown)});
    out.push_back({kZoomIn, at(2, 0), "", m_cam.scale < MaxScale() - 1e-6});
    out.push_back({kZoomOut, at(2, 2), "", m_cam.scale > MinScale() + 1e-6});

    // Places nobody can pin down: buttons along the bottom left, filling
    // upwards when they don't fit on one line.
    const wxFont font = BoldFont(10);
    const int chipH = FromDIP(28);
    const int right = x0 - m;
    int x = m, y = UsableBottom() - m - chipH;
    for (size_t i = 0; i < m_offMap.size(); ++i) {
        const wxString text = wxString::Format("%s (%d)", m_offMap[i].name, m_offMap[i].levels);
        int tw = 0, th = 0;
        GetTextExtent(text, &tw, &th, nullptr, nullptr, &font);
        const int w = tw + FromDIP(20);
        if (x > m && x + w > right) {
            x = m;
            y -= chipH + gap;
        }
        out.push_back({kOffMapBase - static_cast<int>(i), wxRect(x, y, w, chipH), text});
        x += w + gap;
    }
    return out;
}

int StoryWorldMap::HitTest(const wxPoint& at) const {
    for (const Button& b : Buttons()) {
        if (b.rect.Contains(at)) return b.id;
    }
    if (at.y >= UsableBottom()) return kNone;  // the level box's frame
    const int reach = PinRadius() + 4;
    auto inReach = [&](const wxPoint& c, long& dist) {
        const long dx = at.x - c.x, dy = at.y - c.y;
        dist = dx * dx + dy * dy;
        return dist <= long(reach) * reach;
    };
    int best = kNone;
    long bestDist = 0, dist = 0;
    for (size_t i = 0; i < m_pins.size(); ++i) {
        if (!PinVisible(m_pins[i])) continue;
        if (inReach(ToScreen(m_pins[i].x, m_pins[i].y), dist) && (best == kNone || dist < bestDist)) {
            best = static_cast<int>(i);
            bestDist = dist;
        }
    }
    if (!CloseUpOpen() && m_closeUp.IsSet() && inReach(ToScreen(m_closeUp.pinX, m_closeUp.pinY), dist) &&
        (best == kNone || dist < bestDist)) {
        best = kCloseUpPin;
    }
    return best;
}

// ---- Painting ------------------------------------------------------------

void StoryWorldMap::OnPaint(wxPaintEvent&) {
    wxAutoBufferedPaintDC dc(this);
    EnsureCamera();
    dc.SetBackground(wxBrush(wxColour(222, 205, 160)));
    dc.Clear();
    const wxSize size = GetClientSize();
    if (size.x <= 0 || size.y <= 0 || m_cam.scale <= 0) return;

    std::unique_ptr<wxGraphicsContext> gc(wxGraphicsContext::Create(dc));
    if (!gc) return;
    gc->SetAntialiasMode(wxANTIALIAS_DEFAULT);
    gc->SetInterpolationQuality(wxINTERPOLATION_GOOD);

    // The picture, placed by the camera.
    const double left = size.x / 2.0 - m_cam.cx * m_cam.scale;
    const double top = size.y / 2.0 - m_cam.cy * m_cam.scale;
    if (m_bitmap.IsOk()) {
        if (m_gcBitmap.IsNull()) m_gcBitmap = gc->CreateBitmap(m_bitmap);
        gc->DrawBitmap(m_gcBitmap, left, top, PicW() * m_cam.scale, PicH() * m_cam.scale);
    }

    const int radius = PinRadius();
    const int labelSize = std::clamp(size.x / 70, 9, 13);

    auto drawLabel = [&](const wxString& text, double cx, double labelTop, bool bold) {
        gc->SetFont(wxFont(labelSize, wxFONTFAMILY_DEFAULT, wxFONTSTYLE_NORMAL,
                           bold ? wxFONTWEIGHT_BOLD : wxFONTWEIGHT_NORMAL), kInk);
        double tw, th;
        gc->GetTextExtent(text, &tw, &th);
        const double lx = std::clamp(cx - tw / 2, 4.0, std::max(4.0, size.x - tw - 4));
        gc->SetPen(wxPen(kInk, 1));
        gc->SetBrush(wxBrush(wxColour(255, 250, 235, bold ? 240 : 200)));
        gc->DrawRoundedRectangle(lx - 5, labelTop - 2, tw + 10, th + 4, 5);
        gc->DrawText(text, lx, labelTop);
        return th;
    };

    auto drawPin = [&](const wxPoint& c, double r, PinState state, int levels, bool selected, bool closeUp,
                       bool approximate = false) {
        gc->SetPen(*wxTRANSPARENT_PEN);
        gc->SetBrush(wxBrush(wxColour(0, 0, 0, 70)));
        gc->DrawEllipse(c.x - r + 1.5, c.y - r + 2, 2 * r, 2 * r);
        gc->SetBrush(wxBrush(PinColour(state)));
        gc->SetPen(wxPen(selected ? kInk : *wxWHITE, selected ? 3 : 2));
        gc->DrawEllipse(c.x - r, c.y - r, 2 * r, 2 * r);
        if (approximate) {
            // A dashed ring: the spot is only approximate.
            wxPen dashed(selected ? kInk : wxColour(60, 45, 30), 2, wxPENSTYLE_SHORT_DASH);
            gc->SetBrush(*wxTRANSPARENT_BRUSH);
            gc->SetPen(dashed);
            gc->DrawEllipse(c.x - r - 5, c.y - r - 5, 2 * r + 10, 2 * r + 10);
        }
        if (closeUp) {
            // A second ring: this pin opens a close-up.
            gc->SetBrush(*wxTRANSPARENT_BRUSH);
            gc->SetPen(wxPen(selected ? kInk : *wxWHITE, 2));
            gc->DrawEllipse(c.x - r - 4, c.y - r - 4, 2 * r + 8, 2 * r + 8);
        }
        if (r >= 8 && levels > 0) {
            gc->SetFont(wxFont(std::max(7, int(r * 0.9)), wxFONTFAMILY_DEFAULT, wxFONTSTYLE_NORMAL,
                               wxFONTWEIGHT_BOLD), *wxWHITE);
            const wxString n = wxString::Format("%d", levels);
            double tw, th;
            gc->GetTextExtent(n, &tw, &th);
            gc->DrawText(n, c.x - tw / 2, c.y - th / 2);
        }
    };

    // Zoomed out, the regions in the close-up share one pin.
    if (!CloseUpOpen() && m_closeUp.IsSet()) {
        int levels = 0;
        bool anyOpen = false, allDone = true, any = false, selectedInside = false;
        for (const auto& pin : m_pins) {
            if (!pin.inCloseUp) continue;
            any = true;
            levels += pin.levels;
            if (pin.state == PinState::Open) anyOpen = true;
            if (pin.state != PinState::Done) allDone = false;
            if (pin.id == m_selected) selectedInside = true;
        }
        if (any) {
            const PinState state = allDone ? PinState::Done : anyOpen ? PinState::Open : PinState::Locked;
            const wxPoint c = ToScreen(m_closeUp.pinX, m_closeUp.pinY);
            const bool hover = m_hover == kCloseUpPin;
            const double r = radius * (hover ? 1.6 : 1.4);
            drawPin(c, r, state, levels, selectedInside, true);
            drawLabel(wxString::FromUTF8(kMagnifier) + " " + m_closeUp.name, c.x, c.y + r + 8,
                      selectedInside || hover);
        }
    }

    // Unselected pins first, then the hovered and selected ones on top.
    std::vector<size_t> order;
    for (size_t i = 0; i < m_pins.size(); ++i) if (PinVisible(m_pins[i])) order.push_back(i);
    std::stable_sort(order.begin(), order.end(), [this](size_t a, size_t b) {
        auto rank = [this](size_t i) {
            return m_pins[i].id == m_selected ? 2 : (static_cast<int>(i) == m_hover ? 1 : 0);
        };
        return rank(a) < rank(b);
    });
    for (size_t i : order) {
        const Pin& pin = m_pins[i];
        const wxPoint c = ToScreen(pin.x, pin.y);
        const bool selected = pin.id == m_selected;
        const bool hover = static_cast<int>(i) == m_hover;
        const double r = selected ? radius * 1.35 : (hover ? radius * 1.2 : radius);
        drawPin(c, r, pin.state, pin.levels, selected, false, pin.approximate);
        // Zoomed in there's room to name every place; zoomed out only the
        // selected or hovered one.
        const wxString label = pin.approximate ? pin.name + " (approx.)" : pin.name;
        if (CloseUpOpen() || selected || hover) {
            drawLabel(label, c.x, c.y + r + (pin.approximate ? 9 : 5), selected || hover);
        }
    }

    // The brown frame round the level box (the box itself is a child window).
    if (m_boxTop >= 0) {
        gc->SetPen(*wxTRANSPARENT_PEN);
        gc->SetBrush(wxBrush(wxColour(0, 0, 0, 60)));
        gc->DrawRoundedRectangle(kBoxMargin - kBoxFrame + 2, m_boxTop + 3, size.x - 2 * (kBoxMargin - kBoxFrame),
                                 size.y - m_boxTop, 10);
        gc->SetBrush(wxBrush(Theme::ClueColour(GuessColor::Green)));
        gc->DrawRoundedRectangle(kBoxMargin - kBoxFrame, m_boxTop, size.x - 2 * (kBoxMargin - kBoxFrame),
                                 size.y - m_boxTop - (kBoxMargin - kBoxFrame), 10);
    }

    // The star total, top right.
    const int m = FromDIP(kMargin);
    {
        gc->SetFont(BoldFont(14), kInk);
        const wxString n = wxString::Format("%d", m_totalStars);
        double tw, th;
        gc->GetTextExtent(n, &tw, &th);
        const double h = FromDIP(34), starR = h * 0.3;
        const double w = tw + starR * 2 + FromDIP(26);
        const double x = size.x - m - w;
        gc->SetPen(wxPen(kInk, 1));
        gc->SetBrush(wxBrush(wxColour(255, 250, 235, 235)));
        gc->DrawRoundedRectangle(x, m, w, h, 8);
        gc->SetBrush(wxBrush(wxColour(222, 170, 20)));
        gc->SetPen(wxPen(wxColour(150, 100, 0), 1));
        gc->DrawPath(StarPath(*gc, x + FromDIP(10) + starR, m + h / 2, starR));
        gc->DrawText(n, x + FromDIP(16) + starR * 2, m + (h - th) / 2);
    }

    // The colour hint, under the top bar.
    // (Left out when the level box leaves only a little map showing.)
    if (!m_hint.empty() && UsableBottom() >= FromDIP(380)) {
        gc->SetFont(wxFont(9, wxFONTFAMILY_DEFAULT, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_NORMAL), kInk);
        const double width = size.x - 2 * m - FromDIP(16);
        const std::vector<wxString> lines = WrapLines(*gc, m_hint, width);
        double lineH = 0, maxW = 0;
        for (const wxString& line : lines) {
            double tw, th;
            gc->GetTextExtent(line, &tw, &th);
            lineH = std::max(lineH, th);
            maxW = std::max(maxW, tw);
        }
        const double y = m + FromDIP(34) + FromDIP(6);
        gc->SetPen(*wxTRANSPARENT_PEN);
        gc->SetBrush(wxBrush(wxColour(255, 250, 235, 210)));
        gc->DrawRoundedRectangle(m, y, maxW + FromDIP(16), lineH * lines.size() + FromDIP(8), 6);
        for (size_t i = 0; i < lines.size(); ++i) gc->DrawText(lines[i], m + FromDIP(8), y + FromDIP(4) + i * lineH);
    }

    // Buttons: Main Menu, the arrow pad, zoom and the off-map places.
    for (const Button& b : Buttons()) {
        const bool hover = b.id == m_hover && b.enabled;
        wxColour fill = Theme::Accent();
        wxColour ink = Theme::AccentText();
        bool selectedPlace = false;
        if (b.id <= kOffMapBase) {
            const Pin& place = m_offMap[kOffMapBase - b.id];
            fill = PinColour(place.state);
            ink = *wxWHITE;
            selectedPlace = place.id == m_selected;
            if (selectedPlace) fill = fill.ChangeLightness(75);
        }
        if (!b.enabled) fill = wxColour(170, 165, 150);
        if (hover) fill = fill.ChangeLightness(85);
        const wxRect& r = b.rect;
        gc->SetPen(*wxTRANSPARENT_PEN);
        gc->SetBrush(wxBrush(wxColour(0, 0, 0, 60)));
        gc->DrawRoundedRectangle(r.x + 1.5, r.y + 2, r.width, r.height, 8);
        gc->SetPen(wxPen(kInk, selectedPlace ? 2 : 1));
        gc->SetBrush(wxBrush(fill));
        gc->DrawRoundedRectangle(r.x, r.y, r.width, r.height, 8);

        const double cx = r.x + r.width / 2.0, cy = r.y + r.height / 2.0;
        const double s = r.height * 0.22;  // icon half-size
        gc->SetPen(wxPen(ink, 3));
        gc->SetBrush(wxBrush(ink));
        switch (b.id) {
            case kUp: case kDown: case kLeft: case kRight: {
                // A triangle pointing the way the map moves to.
                const double dx = b.id == kLeft ? -1 : b.id == kRight ? 1 : 0;
                const double dy = b.id == kUp ? -1 : b.id == kDown ? 1 : 0;
                wxGraphicsPath path = gc->CreatePath();
                path.MoveToPoint(cx + dx * s, cy + dy * s);
                path.AddLineToPoint(cx - dx * s * 0.7 - dy * s, cy - dy * s * 0.7 - dx * s);
                path.AddLineToPoint(cx - dx * s * 0.7 + dy * s, cy - dy * s * 0.7 + dx * s);
                path.CloseSubpath();
                gc->SetPen(*wxTRANSPARENT_PEN);
                gc->FillPath(path);
                break;
            }
            case kZoomIn:
                gc->StrokeLine(cx - s, cy, cx + s, cy);
                gc->StrokeLine(cx, cy - s, cx, cy + s);
                break;
            case kZoomOut:
                gc->StrokeLine(cx - s, cy, cx + s, cy);
                break;
            case kReset:
                // A ring with a dot: back to the whole map.
                gc->SetBrush(*wxTRANSPARENT_BRUSH);
                gc->SetPen(wxPen(ink, 2));
                gc->DrawEllipse(cx - s, cy - s, 2 * s, 2 * s);
                gc->SetBrush(wxBrush(ink));
                gc->SetPen(*wxTRANSPARENT_PEN);
                gc->DrawEllipse(cx - s * 0.4, cy - s * 0.4, s * 0.8, s * 0.8);
                break;
            default: {
                gc->SetFont(BoldFont(b.id == kBack ? 11 : 10), ink);
                double tw, th;
                gc->GetTextExtent(b.text, &tw, &th);
                gc->DrawText(b.text, cx - tw / 2, cy - th / 2);
                break;
            }
        }
    }
}

// ---- Input ---------------------------------------------------------------

void StoryWorldMap::OnSize(wxSizeEvent& event) {
    event.Skip();
    RelayoutBox();
    if (m_cam.scale > 0) m_cam = Clamped(m_cam);
    else EnsureCamera();
    Refresh();
}

void StoryWorldMap::Activate(int hit) {
    const wxSize size = GetClientSize();
    const wxPoint middle(size.x / 2, UsableBottom() / 2);
    if (hit >= 0) {
        const std::string id = m_pins[hit].id;
        m_selected = id;
        Refresh();
        // The screen rebuilds the level box on select, so not from inside
        // this click handler.
        CallAfter([this, id]() { if (m_onSelect) m_onSelect(id); });
    } else if (hit <= kOffMapBase) {
        const std::string id = m_offMap[kOffMapBase - hit].id;
        m_selected = id;
        Refresh();
        CallAfter([this, id]() { if (m_onSelect) m_onSelect(id); });
    } else if (hit == kCloseUpPin) {
        Camera cam;
        // A little closer than the whole square, so its pins have room.
        cam.scale = CloseUpScale() * 1.3;
        cam.cx = PicW() * (m_closeUp.x + m_closeUp.size / 2) / 100;
        cam.cy = PicH() * (m_closeUp.y + m_closeUp.size / 2) / 100;
        AnimateTo(cam);
    } else if (hit == kBack) {
        CallAfter([this]() { if (m_onBack) m_onBack(); });
    } else if (hit == kZoomIn) {
        ZoomAround(1.6, middle, true);
    } else if (hit == kZoomOut) {
        ZoomAround(1 / 1.6, middle, true);
    } else if (hit == kReset) {
        ResetView();
    } else if (hit == kNone) {
        CallAfter([this]() { if (m_onEmptyClick) m_onEmptyClick(); });
    }
}

void StoryWorldMap::OnLeftDown(wxMouseEvent& event) {
    SetFocus();
    m_pressAt = m_lastDrag = event.GetPosition();
    m_pressHit = HitTest(event.GetPosition());
    m_dragging = false;
    if (!HasCapture()) CaptureMouse();
    if (IsArrow(m_pressHit)) {
        // A tap slides a quarter of the screen; holding keeps it sliding.
        Step(m_pressHit, 0.25, true);
        m_holdHit = m_pressHit;
        m_holdTimer.StartOnce(400);
    }
}

void StoryWorldMap::OnLeftUp(wxMouseEvent& event) {
    if (HasCapture()) ReleaseMouse();
    StopHold();
    if (!m_dragging) {
        const int hit = HitTest(event.GetPosition());
        if (hit == m_pressHit && !IsArrow(hit)) Activate(hit);
    }
    m_dragging = false;
    m_pressHit = kNone;
    SetCursor(m_hover != kNone ? wxCursor(wxCURSOR_HAND) : wxNullCursor);
}

void StoryWorldMap::OnDoubleClick(wxMouseEvent& event) {
    const int hit = HitTest(event.GetPosition());
    if (hit == kNone) {
        ZoomAround(2, event.GetPosition(), true);
    } else if (hit < 0 && hit != kCloseUpPin) {
        // A quick second tap on a button counts as another press.
        OnLeftDown(event);
    }
}

void StoryWorldMap::OnMotion(wxMouseEvent& event) {
    const wxPoint pos = event.GetPosition();
    // Dragging the map (a press on a button never drags).
    const bool draggable = m_pressHit >= 0 || m_pressHit == kNone || m_pressHit == kCloseUpPin;
    if (event.LeftIsDown() && HasCapture() && draggable) {
        if (!m_dragging && (std::abs(pos.x - m_pressAt.x) > kDragSlop || std::abs(pos.y - m_pressAt.y) > kDragSlop)) {
            m_dragging = true;
            m_animTimer.Stop();
            SetCursor(wxCursor(wxCURSOR_SIZING));
            UnsetToolTip();
        }
        if (m_dragging) {
            Pan(m_lastDrag.x - pos.x, m_lastDrag.y - pos.y, false);
            m_lastDrag = pos;
            return;
        }
    }
    const int hit = HitTest(pos);
    if (hit != m_hover) {
        m_hover = hit;
        if (!HasCapture()) SetCursor(hit != kNone ? wxCursor(wxCURSOR_HAND) : wxNullCursor);
        wxString tip;
        if (hit >= 0) {
            const Pin& pin = m_pins[hit];
            tip = wxString::Format("%s%s: %d %s", pin.name, pin.approximate ? " (approximate spot)" : "",
                                   pin.levels, pin.levels == 1 ? "level" : "levels");
        } else if (hit == kCloseUpPin) {
            tip = "Zoom in to " + m_closeUp.name;
        } else if (hit == kZoomIn) {
            tip = "Zoom in";
        } else if (hit == kZoomOut) {
            tip = "Zoom out";
        } else if (hit == kReset) {
            tip = "Show the whole map";
        } else if (hit == kUp) {
            tip = "Move north";
        } else if (hit == kDown) {
            tip = "Move south";
        } else if (hit == kLeft) {
            tip = "Move west";
        } else if (hit == kRight) {
            tip = "Move east";
        }
        if (tip.empty()) UnsetToolTip();
        else SetToolTip(tip);
        Refresh();
    }
    event.Skip();
}

void StoryWorldMap::OnWheel(wxMouseEvent& event) {
    const double steps = double(event.GetWheelRotation()) / std::max(1, event.GetWheelDelta());
    if (event.GetWheelAxis() == wxMOUSE_WHEEL_HORIZONTAL) {
        Pan(steps * 40, 0, false);
    } else if (event.ShiftDown()) {
        Pan(-steps * 40, 0, false);
    } else {
        ZoomAround(std::pow(1.25, steps), event.GetPosition(), false);
    }
}

void StoryWorldMap::OnKeyDown(wxKeyEvent& event) {
    const wxSize size = GetClientSize();
    const wxPoint middle(size.x / 2, UsableBottom() / 2);
    switch (event.GetKeyCode()) {
        case WXK_UP: case WXK_NUMPAD_UP: Step(kUp, 0.25, true); break;
        case WXK_DOWN: case WXK_NUMPAD_DOWN: Step(kDown, 0.25, true); break;
        case WXK_LEFT: case WXK_NUMPAD_LEFT: Step(kLeft, 0.25, true); break;
        case WXK_RIGHT: case WXK_NUMPAD_RIGHT: Step(kRight, 0.25, true); break;
        case '+': case '=': case WXK_ADD: case WXK_NUMPAD_ADD: ZoomAround(1.6, middle, true); break;
        case '-': case '_': case WXK_SUBTRACT: case WXK_NUMPAD_SUBTRACT: ZoomAround(1 / 1.6, middle, true); break;
        case '0': case WXK_HOME: case WXK_NUMPAD_HOME: ResetView(); break;
        default: event.Skip(); break;
    }
}

void StoryWorldMap::OnZoomGesture(wxZoomGestureEvent& event) {
    if (event.IsGestureStart() || m_gestureStartScale <= 0) m_gestureStartScale = m_cam.scale;
    const double want = m_gestureStartScale * event.GetZoomFactor();
    if (m_cam.scale > 0) ZoomAround(want / m_cam.scale, event.GetPosition(), false);
    if (event.IsGestureEnd()) m_gestureStartScale = 0;
}

void StoryWorldMap::OnHoldTimer(wxTimerEvent&) {
    if (m_holdHit == kNone) return;
    if (!m_holdTimer.IsRunning() || m_holdTimer.IsOneShot()) {
        m_animTimer.Stop();
        m_holdTimer.Start(30);  // keep sliding while it's held
    }
    Step(m_holdHit, 0.03, false);
}

void StoryWorldMap::StopHold() {
    m_holdTimer.Stop();
    m_holdHit = kNone;
}
