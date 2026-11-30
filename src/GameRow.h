#pragma once

#include <wx/wx.h>
#include <vector>
#include <string>

#include "GuessColor.h"

// The book dropdown: draws itself so its clue colour shows on every
// platform (a native read-only wxComboBox ignores its colours on Windows).
class BookPicker;

class GameRow : public wxPanel {
public:
    explicit GameRow(wxWindow* parent, const wxArrayString& books);

    void setDisabled(bool disabled);
    bool isComplete() const;

    // The selected book's dataset key ("1samuel"), though the dropdown shows
    // tidy names ("1 Samuel").
    std::string getBook() const;
    std::vector<std::string> getDigits() const;
    std::vector<wxTextCtrl*> GetDigitCtrls();

    void setBookColor(GuessColor color);
    // Replaces the book list (tidy names). A single remaining book is
    // selected for the player (used by book hints).
    void SetBooks(const wxArrayString& books);
    void setDigitColors(const std::vector<GuessColor>& colors);
    void lockSubmitted();
    // Fills in a guess made earlier (book key + 4 digits), e.g. when resuming
    // a saved Story Mode verse. Colours/locking are applied separately.
    void SetGuess(const std::string& bookKey, const std::vector<std::string>& digits);

    // Clears the row back to its pre-game state (empty book/digits, default
    // colors, unlocked, disabled) so a finished game can be replayed.
    void Reset();

private:
    BookPicker* m_bookSelect;
    wxTextCtrl* m_c1;
    wxTextCtrl* m_c2;
    wxTextCtrl* m_v1;
    wxTextCtrl* m_v2;
    bool m_isBookLocked = false;
    wxString m_lockedBookSelection;
    
    void SetupUi(const wxArrayString& books);
    wxTextCtrl* CreateDigitInput();
};
