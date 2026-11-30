#pragma once

#include <wx/dialog.h>

// "What the colours mean": brown, tan and black, each with a sample square,
// and an example guess drawn like a game row. Shows on the first game
// (BibirbleWindow::ShowColourGuideOnce) and from the game's "What the colours
// mean" button. The same as the web version's colour guide.
class ColourGuideDialog : public wxDialog {
public:
    explicit ColourGuideDialog(wxWindow* parent);
};
