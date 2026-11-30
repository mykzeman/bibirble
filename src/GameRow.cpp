#include "GameRow.h"

#include <wx/odcombo.h>

#include "BibleData.h"
#include "Theme.h"

// A read-only book list that paints its own box, so the clue colour fills it
// on Windows, Linux and macOS alike. A native read-only wxComboBox (and
// wxChoice) is drawn by Windows itself, which ignores SetBackgroundColour:
// the book's colour never showed there.
class BookPicker : public wxOwnerDrawnComboBox {
public:
    BookPicker(wxWindow* parent, const wxArrayString& books)
        : wxOwnerDrawnComboBox(parent, wxID_ANY, "", wxDefaultPosition, wxDefaultSize, books, wxCB_READONLY) {}

    void SetClue(const wxColour& background, const wxColour& text) {
        m_clueBackground = background;
        m_clueText = text;
        Refresh();
    }

    void ClearClue() { SetClue(wxNullColour, wxNullColour); }

    // The picked book's name, or "" (GetStringSelection is ambiguous here: the
    // text box part has one too).
    wxString PickedName() const {
        const int i = GetSelection();
        return i == wxNOT_FOUND ? wxString() : GetString(i);
    }

protected:
    void OnDrawBackground(wxDC& dc, const wxRect& rect, int item, int flags) const override {
        wxOwnerDrawnComboBox::OnDrawBackground(dc, rect, item, flags);
        // The closed box (not the open list) shows the clue, even while it
        // has focus, which would otherwise paint it in the highlight colour.
        if ((flags & wxODCB_PAINTING_CONTROL) && m_clueBackground.IsOk()) {
            dc.SetBrush(wxBrush(m_clueBackground));
            dc.SetPen(wxPen(m_clueBackground));
            dc.DrawRectangle(rect);
            dc.SetTextForeground(m_clueText);
        }
    }

    // Book names centred top to bottom, in the box and in the open list.
    void OnDrawItem(wxDC& dc, const wxRect& rect, int item, int flags) const override {
        if (item == wxNOT_FOUND) return;
        const int x = rect.x + ((flags & wxODCB_PAINTING_CONTROL) ? GetMargins().x : FromDIP(4));
        dc.DrawText(GetString(item), x, rect.y + (rect.height - dc.GetCharHeight()) / 2);
    }

    // Roomier list rows, easier to tap than the default.
    wxCoord OnMeasureItem(size_t) const override { return GetCharHeight() + FromDIP(10); }

private:
    wxColour m_clueBackground;
    wxColour m_clueText;
};

GameRow::GameRow(wxWindow* parent, const wxArrayString& books)
    : wxPanel(parent) {
    SetupUi(books);
    setDisabled(true);
}
wxTextCtrl* GameRow::CreateDigitInput() {
    wxTextCtrl* edit = new wxTextCtrl(this, wxID_ANY, "", wxDefaultPosition, 
                                      wxDefaultSize);
    edit->SetMinSize(FromDIP(wxSize(30, 36)));
    edit->SetMaxLength(1);
    wxFont font(14, wxFONTFAMILY_DEFAULT, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_NORMAL);
    edit->SetFont(font);
    return edit;
}
void GameRow::SetupUi(const wxArrayString& books) {
    wxBoxSizer* layout = new wxBoxSizer(wxHORIZONTAL);
    
    // Book Dropdown
    m_bookSelect = new BookPicker(this, books);
    m_bookSelect->SetMinSize(FromDIP(wxSize(110, 36)));
    m_bookSelect->Bind(wxEVT_COMBOBOX, [this](wxCommandEvent& event) {
        if (m_isBookLocked) {
            m_bookSelect->SetStringSelection(m_lockedBookSelection);
            return;
        }
        m_lockedBookSelection = m_bookSelect->PickedName();
        event.Skip();
    });
    // Everything stretches with the window: the book list gets the most
    // room, and the four digit boxes share the rest equally.
    layout->Add(m_bookSelect, 4, wxEXPAND | wxALL, 4);
    
    // Chapter inputs
    m_c1 = CreateDigitInput();
    layout->Add(m_c1, 1, wxEXPAND | wxALL, 4);
    
    m_c2 = CreateDigitInput();
    layout->Add(m_c2, 1, wxEXPAND | wxALL, 4);
    
    // Colon separator
    wxStaticText* sep = new wxStaticText(this, wxID_ANY, ":");
    wxFont sepFont(14, wxFONTFAMILY_DEFAULT, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_BOLD);
    sep->SetFont(sepFont);
    layout->Add(sep, 0, wxALIGN_CENTER | wxALL, 4);
    
    // Verse inputs
    m_v1 = CreateDigitInput();
    layout->Add(m_v1, 1, wxEXPAND | wxALL, 4);
    
    m_v2 = CreateDigitInput();
    layout->Add(m_v2, 1, wxEXPAND | wxALL, 4);
    
    SetSizer(layout);
}



void GameRow::setDisabled(bool disabled) {
    if (!disabled) {
        m_isBookLocked = false;
        m_lockedBookSelection = m_bookSelect->PickedName();
    }

    m_bookSelect->Enable(!disabled);
    m_c1->Enable(!disabled);
    m_c2->Enable(!disabled);
    m_v1->Enable(!disabled);
    m_v2->Enable(!disabled);
    m_c1->SetEditable(!disabled);
    m_c2->SetEditable(!disabled);
    m_v1->SetEditable(!disabled);
    m_v2->SetEditable(!disabled);
}

bool GameRow::isComplete() const {
    if (m_bookSelect->PickedName().IsEmpty()) return false;
    if (m_c1->GetValue().IsEmpty()) return false;
    if (m_c2->GetValue().IsEmpty()) return false;
    if (m_v1->GetValue().IsEmpty()) return false;
    if (m_v2->GetValue().IsEmpty()) return false;
    return true;
}

std::string GameRow::getBook() const {
    // The dropdown shows tidy names ("1 Samuel"); the game uses dataset keys.
    return BibleData::BookKeyFromDisplayName(
        std::string(m_bookSelect->PickedName().utf8_str()));
}

std::vector<std::string> GameRow::getDigits() const {
    return {
        std::string(m_c1->GetValue().mb_str()),
        std::string(m_c2->GetValue().mb_str()),
        std::string(m_v1->GetValue().mb_str()),
        std::string(m_v2->GetValue().mb_str())
    };
}

namespace {
void ApplyGuessColor(wxWindow* ctrl, GuessColor color) {
    ctrl->SetBackgroundColour(Theme::ClueColour(color));
    ctrl->SetForegroundColour(Theme::ClueTextColour(color));
    ctrl->Refresh();
}
}  // namespace

void GameRow::setBookColor(GuessColor color) {
    m_bookSelect->SetClue(Theme::ClueColour(color), Theme::ClueTextColour(color));
}

void GameRow::SetBooks(const wxArrayString& books) {
    wxString current = m_bookSelect->PickedName();
    m_bookSelect->Set(books);
    if (books.size() == 1) {
        m_bookSelect->SetSelection(0);
    } else if (!current.IsEmpty()) {
        m_bookSelect->SetStringSelection(current);
    }
    m_lockedBookSelection = m_bookSelect->PickedName();
}

void GameRow::setDigitColors(const std::vector<GuessColor>& colors) {
    std::vector<wxTextCtrl*> edits = {m_c1, m_c2, m_v1, m_v2};

    for (size_t i = 0; i < colors.size() && i < edits.size(); ++i) {
        ApplyGuessColor(edits[i], colors[i]);
    }
}

std::vector<wxTextCtrl*> GameRow::GetDigitCtrls() {
    return { m_c1, m_c2, m_v1, m_v2 };
}

void GameRow::Reset() {
    m_isBookLocked = false;
    m_lockedBookSelection.Clear();

    m_bookSelect->SetSelection(wxNOT_FOUND);
    m_c1->Clear();
    m_c2->Clear();
    m_v1->Clear();
    m_v2->Clear();

    m_bookSelect->ClearClue();
    for (auto* ctrl : {m_c1, m_c2, m_v1, m_v2}) {
        ctrl->SetBackgroundColour(wxNullColour);
        ctrl->SetForegroundColour(wxNullColour);
        ctrl->Refresh();
    }

    setDisabled(true);
}

void GameRow::lockSubmitted() {
    m_isBookLocked = true;
    m_lockedBookSelection = m_bookSelect->PickedName();

    // Keep controls visually enabled so custom result colours remain visible.
    m_bookSelect->Enable(true);
    m_c1->Enable(true);
    m_c2->Enable(true);
    m_v1->Enable(true);
    m_v2->Enable(true);
    m_c1->SetEditable(false);
    m_c2->SetEditable(false);
    m_v1->SetEditable(false);
    m_v2->SetEditable(false);
}

void GameRow::SetGuess(const std::string& bookKey, const std::vector<std::string>& digits) {
    const wxString name = wxString::FromUTF8(BibleData::BookDisplayName(bookKey));
    if (m_bookSelect->FindString(name) == wxNOT_FOUND) m_bookSelect->Append(name);
    m_bookSelect->SetStringSelection(name);
    wxTextCtrl* ctrls[] = {m_c1, m_c2, m_v1, m_v2};
    for (size_t i = 0; i < 4 && i < digits.size(); ++i) ctrls[i]->ChangeValue(digits[i]);
}
