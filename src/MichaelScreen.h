#pragma once

#include <wx/wx.h>
#include <wx/scrolwin.h>
#include <functional>
#include <vector>

#include "MichaelEvent.h"

// The Michael Event's screen (swapped in by BibirbleWindow like the others):
// the reference, the tries so far as coloured words, one box per word for this
// try, and the Bible keyboard. Words that were right stay filled in. The same
// as the web version's Michael screen (scripts/michael.js).
class MichaelScreen : public wxPanel {
public:
    using Callback = std::function<void()>;

    explicit MichaelScreen(wxWindow* parent);

    void SetOnBack(Callback cb) { m_onBack = std::move(cb); }
    // Called after every try, to save the game.
    void SetOnGuess(Callback cb) { m_onGuess = std::move(cb); }

    // "Read the whole chapter", once the game is over.
    void SetOnReadChapter(Callback cb) { m_onReadChapter = std::move(cb); }

    // game must outlive the screen (it lives in BibirbleWindow).
    void Show(MichaelGame& game, const wxString& title, const wxString& notice);
    using wxPanel::Show;

private:
    void Rebuild();
    void BuildKeyboard();
    void OnKey(const wxString& key);
    void OnSubmit();
    // Space or pasted text: one word per box, going on to the next.
    void SpreadWords(size_t box);
    // Focuses the next (1) or last (-1) box still to fill in.
    void MoveFrom(size_t box, int step);
    size_t CurrentBox() const;

    MichaelGame* m_game = nullptr;
    wxString m_title;
    wxString m_notice;
    Callback m_onBack;
    Callback m_onGuess;
    Callback m_onReadChapter;
    wxScrolledWindow* m_page = nullptr;
    wxPanel* m_keyboard = nullptr;
    wxStaticText* m_status = nullptr;
    std::vector<wxTextCtrl*> m_boxes;
    size_t m_focused = 0;
};
