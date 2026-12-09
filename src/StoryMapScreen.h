#pragma once

#include <wx/wx.h>
#include <wx/scrolwin.h>
#include "StoryWorldMap.h"
#include <functional>
#include <set>
#include <string>

#include "BibleData.h"
#include "StoryMap.h"
#include "StoryProgress.h"

// Story Mode's map screen: the Bible lands picture (StoryWorldMap) fills it,
// with a pin on every region that has levels and the Main Menu button, star
// total and colour hint drawn on top. Picking a place opens a brown box over
// the bottom of the map with that region's levels: their area, best stars,
// Play / Retry / Continue buttons and a per-level Hard Mode toggle (unlocked at
// 4+ stars). Locked bonus levels and a locked bonus area are not shown at all.
// ShowMap() refreshes the pins and the box whenever progress changes or
// another region is picked; the map itself (and where it's moved to) stays.
class StoryMapScreen : public wxPanel {
public:
    using BackCallback = std::function<void()>;
    using PlayCallback = std::function<void(const std::string& levelKey, bool hardMode)>;

    explicit StoryMapScreen(wxWindow* parent);

    void SetOnBack(BackCallback cb) { m_onBack = std::move(cb); }
    void SetOnPlay(PlayCallback cb) { m_onPlay = std::move(cb); }

    void ShowMap(const StoryMap& map, const StoryProgress& progress, const BibleData& bible, bool allowMature);

private:
    void Rebuild();
    void AddLevelRow(wxWindow* parent, wxSizer* sizer, const StoryLevel& level, const wxString& areaTitle,
                     const StoryProgress& progress, const BibleData& bible, bool allowMature,
                     const std::set<std::string>& nextUp);

    // What the last ShowMap() was given (owned by BibirbleWindow), so picking
    // a region can rebuild the screen.
    const StoryMap* m_map = nullptr;
    const StoryProgress* m_progress = nullptr;
    const BibleData* m_bible = nullptr;
    bool m_allowMature = false;
    std::string m_selectedRegion;  // "" = pick one (where you're up to)
    bool m_boxOpen = true;         // the level box is showing (closed with its X or a tap on the map)
    bool m_revealed = false;       // the map has been moved to where you're up to once
    StoryWorldMap* m_worldMap = nullptr;
    wxScrolledWindow* m_box = nullptr;  // the brown level box, a child of m_worldMap

    BackCallback m_onBack;
    PlayCallback m_onPlay;
};

// "★★★★☆☆☆": a level's best stars out of its maximum.
wxString StarString(int stars, int maxStars);
