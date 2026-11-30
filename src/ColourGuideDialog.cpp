#include "ColourGuideDialog.h"

#include <wx/wx.h>

#include "GuessColor.h"
#include "Theme.h"

namespace {
// The dialog doesn't resize, so its text wraps at one fixed width.
constexpr int kTextWidth = 380;

wxStaticText* AddText(wxWindow* parent, wxSizer* layout, const wxString& text, int width, bool bold = false) {
    wxStaticText* label = new wxStaticText(parent, wxID_ANY, text);
    label->SetFont(wxFont(11, wxFONTFAMILY_DEFAULT, wxFONTSTYLE_NORMAL,
                          bold ? wxFONTWEIGHT_BOLD : wxFONTWEIGHT_NORMAL));
    label->Wrap(parent->FromDIP(width));
    layout->Add(label, 0, wxLEFT | wxRIGHT | wxTOP, parent->FromDIP(12));
    return label;
}

// A square (or a book box) in a clue colour with centred text, like the
// guess rows.
wxPanel* MakeTile(wxWindow* parent, const wxString& text, GuessColor colour, int width) {
    wxPanel* tile = new wxPanel(parent, wxID_ANY, wxDefaultPosition, parent->FromDIP(wxSize(width, 36)));
    tile->SetMinSize(parent->FromDIP(wxSize(width, 36)));
    tile->SetBackgroundColour(Theme::ClueColour(colour));
    wxStaticText* label = new wxStaticText(tile, wxID_ANY, text);
    label->SetFont(wxFont(13, wxFONTFAMILY_DEFAULT, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_BOLD));
    label->SetBackgroundColour(Theme::ClueColour(colour));
    label->SetForegroundColour(Theme::ClueTextColour(colour));
    wxBoxSizer* centre = new wxBoxSizer(wxVERTICAL);
    centre->AddStretchSpacer();
    centre->Add(label, 0, wxALIGN_CENTER_HORIZONTAL);
    centre->AddStretchSpacer();
    tile->SetSizer(centre);
    return tile;
}
}  // namespace

ColourGuideDialog::ColourGuideDialog(wxWindow* parent)
    : wxDialog(parent, wxID_ANY, "What the colours mean") {
    SetBackgroundColour(*wxWHITE);
    wxBoxSizer* layout = new wxBoxSizer(wxVERTICAL);

    wxStaticText* title = new wxStaticText(this, wxID_ANY, "What the colours mean");
    title->SetFont(wxFont(15, wxFONTFAMILY_DEFAULT, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_BOLD));
    layout->Add(title, 0, wxALIGN_CENTER_HORIZONTAL | wxLEFT | wxRIGHT | wxTOP, FromDIP(12));

    AddText(this, layout, "After each guess, the book and every digit change colour:", kTextWidth);

    struct Meaning {
        GuessColor colour;
        const char* text;
    };
    const Meaning meanings[] = {
        {GuessColor::Green, "Brown: right book, or right digit in the right place."},
        {GuessColor::Yellow, "Tan: a book in the same area, or a digit in the wrong place."},
        {GuessColor::Gray, "Black: wrong book area, or a digit not in the answer."},
    };
    for (const Meaning& m : meanings) {
        wxBoxSizer* row = new wxBoxSizer(wxHORIZONTAL);
        wxPanel* swatch = new wxPanel(this, wxID_ANY, wxDefaultPosition, FromDIP(wxSize(24, 24)), wxBORDER_SIMPLE);
        swatch->SetMinSize(FromDIP(wxSize(24, 24)));
        swatch->SetBackgroundColour(Theme::ClueColour(m.colour));
        row->Add(swatch, 0, wxRIGHT, FromDIP(10));
        wxStaticText* text = new wxStaticText(this, wxID_ANY, m.text);
        text->SetFont(wxFont(11, wxFONTFAMILY_DEFAULT, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_NORMAL));
        text->Wrap(FromDIP(kTextWidth - 34));
        row->Add(text, 1, wxALIGN_CENTER_VERTICAL);
        layout->Add(row, 0, wxLEFT | wxRIGHT | wxTOP, FromDIP(12));
    }

    AddText(this, layout, "Example: the answer is John 3:16 and you guess Luke 23:06.", kTextWidth);

    // Luke 23:06 against John 03:16: Luke is a Gospel too (tan), 3 and 6 are
    // in the right place (brown), 0 is in the answer elsewhere (tan) and 2
    // isn't in it (black).
    wxBoxSizer* example = new wxBoxSizer(wxHORIZONTAL);
    example->Add(MakeTile(this, "Luke", GuessColor::Yellow, 90), 0, wxRIGHT, FromDIP(4));
    example->Add(MakeTile(this, "2", GuessColor::Gray, 36), 0, wxRIGHT, FromDIP(4));
    example->Add(MakeTile(this, "3", GuessColor::Green, 36), 0, wxRIGHT, FromDIP(4));
    wxStaticText* colon = new wxStaticText(this, wxID_ANY, ":");
    colon->SetFont(wxFont(14, wxFONTFAMILY_DEFAULT, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_BOLD));
    example->Add(colon, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, FromDIP(4));
    example->Add(MakeTile(this, "0", GuessColor::Yellow, 36), 0, wxRIGHT, FromDIP(4));
    example->Add(MakeTile(this, "6", GuessColor::Green, 36), 0);
    layout->Add(example, 0, wxALIGN_CENTER_HORIZONTAL | wxTOP, FromDIP(10));

    AddText(this, layout,
            "Luke is tan: it's a Gospel, like John. 3 and 6 are brown, 0 is tan (wrong place) and 2 is black. "
            "The number keys change colour too.",
            kTextWidth);
    AddText(this, layout, "In Hard Mode, a tan book means the same writer (like Moses or Paul) instead.",
            kTextWidth);

    wxButton* ok = new wxButton(this, wxID_OK, "Got it!");
    ok->SetBackgroundColour(Theme::Accent());
    ok->SetForegroundColour(Theme::AccentText());
    ok->SetFont(wxFont(13, wxFONTFAMILY_DEFAULT, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_BOLD));
    ok->SetMinSize(FromDIP(wxSize(140, 40)));
    ok->SetDefault();
    layout->Add(ok, 0, wxALIGN_CENTER_HORIZONTAL | wxALL, FromDIP(14));

    SetSizerAndFit(layout);
    CentreOnParent();
}
