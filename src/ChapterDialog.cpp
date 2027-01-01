#include "ChapterDialog.h"

#include <algorithm>

#include <wx/wx.h>

#include "Theme.h"

ChapterDialog::ChapterDialog(wxWindow* parent, const std::vector<Verse>& chapter, int verse,
                             const wxString& versionShort, bool allowMature)
    : wxDialog(parent, wxID_ANY, "Read the whole chapter", wxDefaultPosition, wxDefaultSize,
               wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER) {
    SetBackgroundColour(*wxWHITE);
    wxBoxSizer* layout = new wxBoxSizer(wxVERTICAL);

    wxString heading;
    if (!chapter.empty()) {
        heading = wxString::FromUTF8(BibleData::BookDisplayName(chapter.front().book));
        heading << " " << chapter.front().chapter << " (" << versionShort << ")";
    }
    wxStaticText* title = new wxStaticText(this, wxID_ANY, heading);
    title->SetFont(wxFont(15, wxFONTFAMILY_DEFAULT, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_BOLD));
    layout->Add(title, 0, wxALIGN_CENTER_HORIZONTAL | wxALL, FromDIP(10));

    wxTextCtrl* text = new wxTextCtrl(this, wxID_ANY, "", wxDefaultPosition, wxDefaultSize,
                                      wxTE_MULTILINE | wxTE_READONLY | wxTE_RICH2 | wxBORDER_NONE);
    text->SetBackgroundColour(*wxWHITE);
    const wxFont plain(13, wxFONTFAMILY_DEFAULT, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_NORMAL);
    const wxFont bold(13, wxFONTFAMILY_DEFAULT, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_BOLD);
    text->SetFont(plain);
    bool hidden = false;
    for (const Verse& v : chapter) {
        if (v.mature && !allowMature) {
            hidden = true;
            continue;
        }
        text->SetDefaultStyle(wxTextAttr(*wxBLACK, *wxWHITE, v.verse == verse ? bold : plain));
        wxString line;
        line << v.verse << "  " << wxString::FromUTF8(v.text) << "\n\n";
        text->AppendText(line);
    }
    if (hidden) {
        text->SetDefaultStyle(wxTextAttr(*wxBLACK, *wxWHITE, plain));
        text->AppendText("Some verses are left out because they're only shown in R18 mode. Your own Bible has them all.");
    }
    layout->Add(text, 1, wxEXPAND | wxLEFT | wxRIGHT, FromDIP(12));

    wxButton* close = new wxButton(this, wxID_OK, "Close");
    close->SetBackgroundColour(Theme::Accent());
    close->SetForegroundColour(Theme::AccentText());
    close->SetFont(wxFont(13, wxFONTFAMILY_DEFAULT, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_BOLD));
    close->SetMinSize(FromDIP(wxSize(140, 40)));
    close->SetDefault();
    layout->Add(close, 0, wxALIGN_CENTER_HORIZONTAL | wxALL, FromDIP(10));

    SetSizer(layout);
    SetMinSize(FromDIP(wxSize(300, 300)));
    // As big as the game's window allows, up to a comfortable reading width.
    const wxSize window = parent->GetSize();
    SetSize(wxSize(std::min(window.x, FromDIP(560)), std::min(window.y, FromDIP(640))));
    CentreOnParent();
    // Start at the top of the chapter.
    text->SetInsertionPoint(0);
    text->ShowPosition(0);
    close->SetFocus();
}
