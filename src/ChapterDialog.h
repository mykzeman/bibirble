#pragma once

#include <vector>

#include <wx/dialog.h>

#include "BibleData.h"

// The chapter reader: "Read the whole chapter" after a game opens the chapter
// the verse is from, in the Bible the game was played in, with the game's verse
// in bold. Mature (R18) verses are left out unless allowMature. The same as the
// web version's chapter reader (scripts/chapter.js).
class ChapterDialog : public wxDialog {
public:
    // chapter: BibleData::getChapter(). verse: the game's verse number.
    // versionShort: the Bible's short name ("KJV").
    ChapterDialog(wxWindow* parent, const std::vector<Verse>& chapter, int verse, const wxString& versionShort,
                  bool allowMature);
};
