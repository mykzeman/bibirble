#include "MichaelScreen.h"

#include <wx/clipbrd.h>
#include <wx/wrapsizer.h>

#include <algorithm>

#include "Theme.h"
#include "WrappingText.h"

namespace {
// The Bible keyboard: made for typing the Bible with two thumbs. The letters
// were placed by a search over every letter pair in the World English Bible
// for the least thumb travel, so the busiest ones are in the middle and common
// pairs like T-H swap thumbs. Then the punctuation, with the commonest marks
// under the thumbs. The same as BIBLE_KEYS in Bibirble-web's michael.js.
const char* const kBibleKeys[] = {"JDLFVZIGX", "CNHRYAEOQ", "KWSMBPTU", ":.,;-!\"'?"};

wxFont Font(int size, bool bold = false) {
    return wxFont(size, wxFONTFAMILY_DEFAULT, wxFONTSTYLE_NORMAL, bold ? wxFONTWEIGHT_BOLD : wxFONTWEIGHT_NORMAL);
}

wxButton* AccentButton(wxWindow* parent, const wxString& label, int size) {
    wxButton* btn = new wxButton(parent, wxID_ANY, label, wxDefaultPosition, wxDefaultSize,
                                 wxBU_EXACTFIT | wxBORDER_NONE);
    btn->SetBackgroundColour(Theme::Accent());
    btn->SetForegroundColour(Theme::AccentText());
    btn->SetFont(Font(size, true));
    return btn;
}
}  // namespace

MichaelScreen::MichaelScreen(wxWindow* parent) : wxPanel(parent) {
    SetBackgroundColour(Theme::Background());
    wxBoxSizer* layout = new wxBoxSizer(wxVERTICAL);
    m_page = new wxScrolledWindow(this);
    m_page->SetScrollRate(0, 10);
    m_page->SetBackgroundColour(*wxWHITE);
    layout->Add(m_page, 1, wxEXPAND | wxALL, 5);
    BuildKeyboard();
    layout->Add(m_keyboard, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 5);
    SetSizer(layout);
}

void MichaelScreen::Show(MichaelGame& game, const wxString& title, const wxString& notice) {
    m_game = &game;
    m_title = title;
    m_notice = notice;
    Rebuild();
}

void MichaelScreen::BuildKeyboard() {
    m_keyboard = new wxPanel(this);
    m_keyboard->SetBackgroundColour(Theme::Background());
    wxBoxSizer* rows = new wxBoxSizer(wxVERTICAL);
    auto addKey = [this](wxBoxSizer* row, const wxString& key) {
        wxButton* btn = AccentButton(m_keyboard, key, key.Length() > 1 ? 12 : 15);
        btn->SetMinSize(wxSize(24, 44));
        btn->Bind(wxEVT_BUTTON, [this, key](wxCommandEvent&) { OnKey(key); });
        row->Add(btn, key.Length() > 3 ? 4 : 1, wxALL, 2);
    };
    for (const char* letters : kBibleKeys) {
        wxBoxSizer* row = new wxBoxSizer(wxHORIZONTAL);
        for (const char* c = letters; *c; ++c) addKey(row, wxString(1, *c));
        if (letters == kBibleKeys[2]) addKey(row, "Del");
        rows->Add(row, 0, wxEXPAND);
    }
    wxBoxSizer* last = new wxBoxSizer(wxHORIZONTAL);
    addKey(last, "(");
    addKey(last, ")");
    addKey(last, "Next word");
    addKey(last, "Submit");
    rows->Add(last, 0, wxEXPAND);
    m_keyboard->SetSizer(rows);
}

void MichaelScreen::Rebuild() {
    const bool over = m_game->Over();
    const size_t count = m_game->answer.size();
    Freeze();
    m_boxes.clear();
    m_page->DestroyChildren();
    wxBoxSizer* layout = new wxBoxSizer(wxVERTICAL);
    auto text = [&](const wxString& label, int size, bool bold) {
        WrappingText* t = new WrappingText(m_page, label, wxALIGN_CENTER_HORIZONTAL);
        t->SetFont(Font(size, bold));
        layout->Add(t, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 10);
        return t;
    };

    wxBoxSizer* top = new wxBoxSizer(wxHORIZONTAL);
    wxButton* back = AccentButton(m_page, "Main Menu", 11);
    back->SetMinSize(FromDIP(wxSize(100, 32)));
    back->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { if (m_onBack) m_onBack(); });
    top->Add(back, 0, wxALIGN_CENTER_VERTICAL);
    top->AddStretchSpacer();
    wxStaticText* title = new wxStaticText(m_page, wxID_ANY, m_title);
    title->SetFont(Font(12, true));
    top->Add(title, 0, wxALIGN_CENTER_VERTICAL);
    layout->Add(top, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 10);

    text(wxString::FromUTF8(m_game->reference + " (" + m_game->versionShort + ")"), 18, true);
    if (!m_notice.IsEmpty()) text(m_notice, 10, false);
    if (m_game->guesses.empty()) {
        text("Write out this verse, one word in each box. Brown: right word, right place. Tan: in the verse, "
             "but somewhere else or its punctuation is off. Black: not in the verse. Punctuation counts, capitals "
             "don't.", 10, false);
    }

    for (size_t g = 0; g < m_game->guesses.size(); ++g) {
        const auto clues = m_game->Clues(g);
        wxWrapSizer* row = new wxWrapSizer(wxHORIZONTAL, 0);
        for (size_t i = 0; i < count; ++i) {
            const wxString word = i < m_game->guesses[g].size() ? wxString::FromUTF8(m_game->guesses[g][i]) : wxString();
            wxPanel* tile = new wxPanel(m_page);
            tile->SetBackgroundColour(Theme::ClueColour(clues[i]));
            wxStaticText* label = new wxStaticText(tile, wxID_ANY, word.IsEmpty() ? wxString("   ") : word);
            label->SetForegroundColour(Theme::ClueTextColour(clues[i]));
            label->SetFont(Font(12, true));
            wxBoxSizer* pad = new wxBoxSizer(wxVERTICAL);
            pad->Add(label, 0, wxALL, 5);
            tile->SetSizer(pad);
            row->Add(tile, 0, wxALL, 2);
        }
        layout->Add(row, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 10);
    }

    if (over) {
        text(m_game->Won()
                 ? wxString::Format("You wrote it! %d/%d. Score: %d%%", (int)m_game->guesses.size(),
                                    MichaelGame::kTries, m_game->Score())
                 : wxString::Format("Out of tries. Keep that one in your heart for next time! Score: %d%%",
                                    m_game->Score()), 12, true);
        text(wxString::FromUTF8(m_game->text), 13, false);
        wxButton* chapter = AccentButton(m_page, "Read the whole chapter", 14);
        chapter->SetMinSize(FromDIP(wxSize(240, 40)));
        chapter->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { if (m_onReadChapter) m_onReadChapter(); });
        layout->Add(chapter, 0, wxALIGN_CENTER | wxLEFT | wxRIGHT | wxTOP, 10);
        wxButton* share = AccentButton(m_page, "Share", 14);
        share->SetMinSize(FromDIP(wxSize(160, 40)));
        share->Bind(wxEVT_BUTTON, [this, share](wxCommandEvent&) {
            if (!wxTheClipboard->Open()) return;
            wxTheClipboard->SetData(new wxTextDataObject(wxString::FromUTF8(m_game->ShareText())));
            wxTheClipboard->Close();
            share->SetLabel("Copied!");
        });
        layout->Add(share, 0, wxALIGN_CENTER | wxALL, 10);
    } else {
        text(wxString::Format("Try %d of %d: %d words", (int)m_game->guesses.size() + 1, MichaelGame::kTries,
                              (int)count), 12, true);
        wxWrapSizer* row = new wxWrapSizer(wxHORIZONTAL, 0);
        for (size_t i = 0; i < count; ++i) {
            wxTextCtrl* box = new wxTextCtrl(m_page, wxID_ANY, "", wxDefaultPosition, wxDefaultSize,
                                             wxTE_PROCESS_ENTER | wxTE_CENTRE);
            box->SetFont(Font(12));
            // About as wide as the word, a small clue to its length.
            const int letters = std::max<int>(3, (int)FullWord(m_game->answer[i]).size());
            box->SetMinSize(wxSize(box->GetCharWidth() * letters + FromDIP(28), -1));
            // The right word with its punctuation off stays, ready to be fixed.
            const std::string last = m_game->guesses.empty() ? "" : m_game->guesses.back()[i];
            if (!last.empty() && PlainWord(last) == PlainWord(m_game->answer[i])) {
                box->ChangeValue(wxString::FromUTF8(last));
                box->SetBackgroundColour(Theme::ClueColour(GuessColor::Yellow));
                box->SetForegroundColour(Theme::ClueTextColour(GuessColor::Yellow));
            }
            // A word that was right in an earlier try stays filled in.
            for (size_t g = 0; g < m_game->guesses.size(); ++g) {
                if (m_game->Clues(g)[i] != GuessColor::Green) continue;
                box->ChangeValue(wxString::FromUTF8(m_game->guesses[g][i]));
                box->SetEditable(false);
                box->SetBackgroundColour(Theme::ClueColour(GuessColor::Green));
                box->SetForegroundColour(Theme::ClueTextColour(GuessColor::Green));
                break;
            }
            box->Bind(wxEVT_SET_FOCUS, [this, i](wxFocusEvent& e) {
                if (i < m_boxes.size() && m_boxes[i]->IsEditable()) m_focused = i;
                e.Skip();
            });
            box->Bind(wxEVT_TEXT, [this, i](wxCommandEvent&) { SpreadWords(i); });
            box->Bind(wxEVT_TEXT_ENTER, [this](wxCommandEvent&) { OnSubmit(); });
            box->Bind(wxEVT_KEY_DOWN, [this, i](wxKeyEvent& e) {
                if (e.GetKeyCode() == WXK_BACK && m_boxes[i]->IsEmpty()) MoveFrom(i, -1);
                else e.Skip();
            });
            m_boxes.push_back(box);
            row->Add(box, 0, wxALL, 2);
        }
        layout->Add(row, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 10);
        m_status = text("", 11, true);
    }
    m_page->SetSizer(layout);
    GetSizer()->Show(m_keyboard, !over);
    Layout();
    m_page->FitInside();
    Thaw();
    // The wrapped rows only know their height once they've been given a width.
    CallAfter([this]() {
        m_page->Layout();
        m_page->FitInside();
        for (size_t i = 0; i < m_boxes.size(); ++i) {
            if (m_boxes[i]->IsEditable()) {
                m_focused = i;
                m_boxes[i]->SetFocus();
                m_boxes[i]->SetInsertionPointEnd();
                break;
            }
        }
        if (m_boxes.empty()) m_page->Scroll(0, m_page->GetVirtualSize().y);
    });
}

size_t MichaelScreen::CurrentBox() const { return std::min(m_focused, m_boxes.size() - 1); }

void MichaelScreen::MoveFrom(size_t box, int step) {
    for (int i = (int)box + step; i >= 0 && i < (int)m_boxes.size(); i += step) {
        if (!m_boxes[i]->IsEditable()) continue;
        m_boxes[i]->SetFocus();
        m_boxes[i]->SetInsertionPointEnd();
        m_focused = i;
        return;
    }
}

void MichaelScreen::SpreadWords(size_t box) {
    if (box >= m_boxes.size()) return;
    const wxString typed = m_boxes[box]->GetValue();
    if (typed.find_first_of(wxString::FromUTF8(" \t\r\n\xE2\x80\x93\xE2\x80\x94")) == wxString::npos) return;
    const auto words = SplitWords(std::string(typed.utf8_str()));
    if (words.size() <= 1) {
        m_boxes[box]->ChangeValue(words.empty() ? wxString() : wxString::FromUTF8(words[0]));
        m_boxes[box]->SetInsertionPointEnd();
        if (!words.empty()) CallAfter([this, box]() { MoveFrom(box, 1); });
        return;
    }
    // Past the brown words only if the text has them too.
    size_t at = box;
    m_boxes[box]->ChangeValue("");
    for (const std::string& word : words) {
        while (at < m_boxes.size() && !m_boxes[at]->IsEditable() &&
               PlainWord(std::string(m_boxes[at]->GetValue().utf8_str())) != PlainWord(word)) ++at;
        if (at >= m_boxes.size()) break;
        if (m_boxes[at]->IsEditable()) m_boxes[at]->ChangeValue(wxString::FromUTF8(word));
        ++at;
    }
    CallAfter([this, at]() { MoveFrom(at - 1, 1); });
}

void MichaelScreen::OnKey(const wxString& key) {
    if (!m_game || m_boxes.empty()) return;
    if (key == "Submit") {
        OnSubmit();
        return;
    }
    const size_t i = CurrentBox();
    wxTextCtrl* box = m_boxes[i];
    const wxString value = box->GetValue();
    if (key == "Next word") {
        MoveFrom(i, 1);
        return;
    }
    if (key == "Del") {
        if (value.IsEmpty()) {
            MoveFrom(i, -1);
            return;
        }
        box->ChangeValue(value.Left(value.Length() - 1));
    } else if (box->IsEditable()) {
        box->ChangeValue(value + key.Lower());
    }
    box->SetFocus();
    box->SetInsertionPointEnd();
}

void MichaelScreen::OnSubmit() {
    if (!m_game || m_game->Over()) return;
    std::vector<std::string> guess;
    bool wrote = false;
    for (wxTextCtrl* box : m_boxes) {
        guess.push_back(std::string(box->GetValue().Trim().Trim(false).utf8_str()));
        if (box->IsEditable() && !PlainWord(guess.back()).empty()) wrote = true;
    }
    if (!wrote) {
        m_status->SetLabel("Write at least one word first.");
        return;
    }
    m_game->guesses.push_back(guess);
    if (m_onGuess) m_onGuess();
    CallAfter([this]() { Rebuild(); });  // not while a box is still handling Enter
}
