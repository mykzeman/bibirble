#include "StartScreen.h"
#include "Theme.h"
#include "WrappingText.h"

#include <ctime>
#include <wx/wrapsizer.h>

#include "SeededRandom.h"

namespace {
// Time left until the next Daily, which arrives at the player's local
// midnight (the same day GetTodayLocalDateString uses). Like the web's
// new Date(y, m, d + 1) - now: mktime rolls day 32 over into the next month
// and gets 23- and 25-hour daylight-saving days right.
wxString FormatCountdownToNextLocalMidnight() {
    std::time_t now = std::time(nullptr);
    std::tm nextMidnight{};
#if defined(_WIN32)
    localtime_s(&nextMidnight, &now);
#else
    localtime_r(&now, &nextMidnight);
#endif
    nextMidnight.tm_mday += 1;
    nextMidnight.tm_hour = 0;
    nextMidnight.tm_min = 0;
    nextMidnight.tm_sec = 0;
    nextMidnight.tm_isdst = -1;  // let mktime work out daylight saving
    int secondsLeft = static_cast<int>(std::difftime(std::mktime(&nextMidnight), now));
    if (secondsLeft < 0) secondsLeft = 0;

    int hrs = secondsLeft / 3600;
    int mins = (secondsLeft % 3600) / 60;
    int secs = secondsLeft % 60;
    return wxString::Format("Next Challenge arrives in: %02d:%02d:%02d", hrs, mins, secs);
}
}  // namespace

StartScreen::StartScreen(wxWindow* parent) : wxScrolledWindow(parent), m_timer(this) {
    SetScrollRate(0, 10);
    SetupUi();

    Bind(wxEVT_TIMER, &StartScreen::UpdateCountdown, this, m_timer.GetId());
    m_timer.Start(1000);
    if (m_countdownText) {
        m_countdownText->SetLabel(FormatCountdownToNextLocalMidnight());
    }
}

namespace {
// The menu banner in Lent. Matches lentBanner in Bibirble-web's game.js.
std::string LentBanner(int position) {
    const std::string cross = "\xE2\x9C\x9D\xEF\xB8\x8E ";  // a plain cross, in the text colour
    const std::string leaf = "\xF0\x9F\x8C\xBF ";            // 🌿
    const int day = LentDay(position);
    const std::string dayText = "day " + std::to_string(day) + " of 40. ";
    switch (position) {
        case 0: return cross + "Ash Wednesday, " + dayText + "Lent begins! Every Daily follows the road to Easter.";
        case 39: return leaf + "Palm Sunday. Hosanna! The King rides into Jerusalem.";
        case 43: return cross + "Maundy Thursday, " + dayText + "The night of the Last Supper.";
        case 44: return cross + "Good Friday, " + dayText + "Jesus gave his life for us.";
        case 45: return cross + "Holy Saturday, " + dayText + "The tomb is sealed. Sunday is coming!";
        case 46: return "\xF0\x9F\x8C\x85 He is risen! Happy Easter! Today's Daily is extra special.";  // 🌅
        default: break;
    }
    if (day == 0) {
        return leaf + "A Sunday in Lent. Sundays aren't part of the 40 days, so today's Daily is a verse of hope.";
    }
    return cross + "Lent, " + dayText + "Every Daily follows the road to Easter.";
}
}  // namespace

void StartScreen::SetupUi() {
    wxColour bgColor = Theme::Background();
    SetBackgroundColour(bgColor);

    wxBoxSizer* layout = new wxBoxSizer(wxVERTICAL);

    // Christmas and Lent: a banner for the season, like the web version.
    if (Theme::SeasonNow() != Season::None) {
        int year, month, day;
        GetTodayLocalDate(year, month, day);
        wxPanel* banner = new wxPanel(this);
        banner->SetBackgroundColour(*wxWHITE);
        wxBoxSizer* bannerLayout = new wxBoxSizer(wxVERTICAL);
        WrappingText* bannerText = new WrappingText(banner, wxString::FromUTF8(
            Theme::SeasonNow() == Season::Lent ? LentBanner(LentPosition(year, month, day))
            : day == 25
            ? std::string("\xF0\x9F\x8E\x81 Merry Christmas! Jesus is born! Today's Daily is extra special.")
            : std::string("\xF0\x9F\x8E\x84 Merry Christmas! Every Daily this season is a Christmas verse.")),
            wxALIGN_CENTER_HORIZONTAL);
        bannerLayout->Add(bannerText, 0, wxALL | wxEXPAND, 10);
        banner->SetSizer(bannerLayout);
        layout->Add(banner, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 10);
    }

    // March 30 to April 2, New Zealand time: the Michael Event.
    int michaelYear;
    if (const int michaelDay = MichaelDay(std::time(nullptr), michaelYear)) {
        wxPanel* card = new wxPanel(this);
        card->SetBackgroundColour(*wxWHITE);
        wxBoxSizer* cardLayout = new wxBoxSizer(wxVERTICAL);
        cardLayout->Add(new WrappingText(card, wxString::Format(
            "Michael Event, day %d of 4. Bibirble in reverse: you get the reference, you write the verse!", michaelDay),
            wxALIGN_CENTER_HORIZONTAL), 0, wxALL | wxEXPAND, 10);
        wxButton* play = new wxButton(card, wxID_ANY, "Play Michael Event");
        play->SetBackgroundColour(Theme::Accent());
        play->SetForegroundColour(Theme::AccentText());
        play->SetFont(wxFont(14, wxFONTFAMILY_DEFAULT, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_BOLD));
        play->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
            if (m_onOpenMichael) m_onOpenMichael();
        });
        cardLayout->Add(play, 0, wxALIGN_CENTER | wxLEFT | wxRIGHT | wxBOTTOM, 10);
        card->SetSizer(cardLayout);
        layout->Add(card, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 10);
    }

    wxStaticText* headline = new wxStaticText(this, wxID_ANY, "Choose a mode to begin");
    wxFont headlineFont(16, wxFONTFAMILY_DEFAULT, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_BOLD);
    headline->SetFont(headlineFont);
    layout->Add(headline, 0, wxALL | wxALIGN_CENTER, 10);

    // A wrap sizer puts the buttons side by side when there's room, and
    // moves them onto a second line in a narrow window instead of clipping.
    wxWrapSizer* actions = new wxWrapSizer(wxHORIZONTAL, wxEXTEND_LAST_ON_EACH_LINE);
    auto makeButton = [&](const wxString& label) {
        wxButton* btn = new wxButton(this, wxID_ANY, label);
        btn->SetBackgroundColour(Theme::Accent());
        btn->SetForegroundColour(Theme::AccentText());
        wxFont btnFont(14, wxFONTFAMILY_DEFAULT, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_BOLD);
        btn->SetFont(btnFont);
        btn->SetMinSize(wxSize(-1, 40));
        return btn;
    };

    wxButton* startDailyBtn = makeButton("Start Daily");
    wxButton* startRandomBtn = makeButton("Start Random");
    wxButton* settingsBtn = makeButton("Settings");

    startDailyBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
        if (m_onStartDaily) m_onStartDaily();
    });
    startRandomBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
        if (m_onStartRandom) m_onStartRandom();
    });
    settingsBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
        if (m_onOpenSettings) m_onOpenSettings();
    });

    actions->Add(startDailyBtn, 1, wxEXPAND | wxALL, 5);
    actions->Add(startRandomBtn, 1, wxEXPAND | wxALL, 5);
    actions->Add(settingsBtn, 1, wxEXPAND | wxALL, 5);
    layout->Add(actions, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 10);

    wxButton* storyBtn = makeButton(wxString::FromUTF8("\xF0\x9F\x93\x96 Story Mode"));  // 📖
    storyBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
        if (m_onOpenStory) m_onOpenStory();
    });
    layout->Add(storyBtn, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 15);

    wxPanel* newsCard = new wxPanel(this);
    newsCard->SetBackgroundColour(*wxWHITE);
    wxBoxSizer* newsLayout = new wxBoxSizer(wxVERTICAL);

    wxStaticText* newsTitle = new wxStaticText(newsCard, wxID_ANY, "What's New");
    wxFont newsFont(14, wxFONTFAMILY_DEFAULT, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_BOLD);
    newsTitle->SetFont(newsFont);
    newsLayout->Add(newsTitle, 0, wxALL, 8);

    auto addHeading = [&](const char* text) {
        wxStaticText* heading = new wxStaticText(newsCard, wxID_ANY, text);
        wxFont font = heading->GetFont();
        font.SetWeight(wxFONTWEIGHT_BOLD);
        heading->SetFont(font);
        newsLayout->Add(heading, 0, wxLEFT | wxRIGHT | wxBOTTOM, 8);
    };
    auto addItems = [&](std::initializer_list<const char*> items) {
        for (const char* text : items) {
            WrappingText* item = new WrappingText(newsCard, wxString::FromUTF8("\xE2\x80\xA2 ") + text);
            newsLayout->Add(item, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 8);
        }
    };

    addHeading("New in this update");
    addItems({
        "Read the whole chapter: a button after every game opens the chapter "
        "the verse is from.",
        "Michael Event: Bibirble in reverse, March 30 to April 2 New Zealand "
        "time. You get the reference and write out the verse, on a keyboard "
        "made for the Bible.",
        "Lent: from Ash Wednesday to Easter the app turns deep red, like "
        "the blood of the Lamb, and the Dailies walk through 40 days of verses to the empty tomb.",
        "Score: every Daily and Random game now ends with a percentage. "
        "Every wrong guess costs 10%.",
        "Full-screen map: Story Mode's map now fills the whole screen. Drag "
        "it, zoom with the + and - buttons, the mouse wheel or a pinch, or "
        "slide it with the arrow pad. Tap a place and its levels open in a "
        "brown box at the bottom.",
        "Updates: Bibirble checks for a new version when it "
        "starts and can install it for you. Settings has a Check now button.",
        "Same seed, any Bible: a seed (and the Daily) now gives the same "
        "verse in every Bible version that has it.",
        "Daily done: opening the Daily after finishing it shows that day's "
        "verse again.",
        "New colours: brown means right, tan means close (the same area, or "
        "a digit in the wrong place) and black means wrong, like the web "
        "version. The book box now shows its colour on Windows too, and the "
        "app icon is brown.",
        "Submit key: Submit now sits on the number keys, under Del. Once the "
        "game is over it turns into one big Share key.",
        "Colour guide: a pop-up on your first game shows what brown, tan and "
        "black mean, with an example guess. The \"What the colours mean\" "
        "button in the game opens it again.",
        "Story map: Story Mode now opens on a map of the Bible lands, from "
        "Rome to Persia. Every level sits where its story happens: tap a "
        "place like Egypt or Babylon, or zoom in on Israel. Places nobody "
        "can pin down, like the Garden of Eden, sit beside the map.",
        "Tutorial: Story Mode's first level, In the Beginning, shows tips "
        "step by step: pick a book, type the digits, and what your colours "
        "mean. Enter now submits a guess too.",
        "Story book list: a Story level's book list only has the books from "
        "its part of the story, not all 66.",
        "Bible versions: pick from 32 public-domain Bibles in Settings, like "
        "the King James Version, Douay-Rheims, Young's Literal and the "
        "Septuagint. Story Mode works in every version, and Bibles with the "
        "Deuterocanon add new areas: Prophet Alternatives and Maccabees.",
        "Hard mode: a tan book now means the same author (like Moses or "
        "Paul), and book hints work in hard mode too, like the web version.",
        "Sharing: no spoilers. The share text shows your grid and score, "
        "not the answer.",
        "Story Mode: journey through the Bible from Creation to the early "
        "church. Each level tells part of the story and asks you 3 verses. "
        "Earn up to 7 stars per level to unlock what comes next, and look "
        "out for hidden prophecy levels.",
        "Daily reset: a new Daily arrives at midnight your time, the same "
        "as the web version.",
        "Christmas: from December 1 to Christmas Day the app gets festive "
        "colours and every Daily is a Christmas verse, with Luke 2:11 on "
        "Christmas Day. Random games can pick Christmas verses too (a "
        "Christmas setting).",
        "Book names: the book dropdown shows tidy names like 1 Thessalonians "
        "and Song of Solomon.",
    });
    addHeading("Earlier");
    addItems({
        "Daily fix: the daily verse now jumps all over the Bible instead of "
        "moving one or two verses a day. Seeds typed as numbers now match the "
        "web version.",
        "1200 useful verses: Useful verses only now has 1200 verses, up from "
        "365, ranked so verses about God, faith and life come first.",
        "Book list: the book dropdown only shows books that have a verse in "
        "the pool you're playing (so Useful mode skips books like Numbers).",
        "R18 mode: verses with mature content are now hidden by default. "
        "Players 18 or older can turn on R18 mode in Settings after picking "
        "their date of birth on a calendar.",
        "Book hints: an accessibility option in Settings. After each guess, "
        "the next book list only shows books that still fit your clues. Not "
        "available in hard mode.",
        "Bible order: books in the dropdown now go Genesis to Revelation.",
        "More useful verses: Useful verses only now has 365 family-friendly "
        "verses, picked to skip genealogies, census lists and measurements.",
        "Useful verses only: play only well-known verses like John 3:16 and "
        "Philippians 4:13.",
        "Poetry is here: Psalms, Proverbs, Job, Lamentations and Song of "
        "Solomon. Psalm 23 included! (Psalms past chapter 99 aren't included "
        "yet, since guesses use two chapter digits.)",
        "Fixed verses: verses that run across two paragraphs now show in full.",
    });

    newsCard->SetSizer(newsLayout);
    layout->Add(newsCard, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 10);

    wxPanel* infoCard = new wxPanel(this);
    infoCard->SetBackgroundColour(*wxWHITE);
    wxBoxSizer* infoLayout = new wxBoxSizer(wxVERTICAL);

    wxStaticText* overviewTitle = new wxStaticText(infoCard, wxID_ANY, "Game Overview");
    wxFont overviewFont(14, wxFONTFAMILY_DEFAULT, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_BOLD);
    overviewTitle->SetFont(overviewFont);
    infoLayout->Add(overviewTitle, 0, wxALL, 8);

    WrappingText* overviewText = new WrappingText(infoCard,
        "Guess the verse by selecting the correct book and entering the "
        "chapter:verse digits. Brown means exact match, tan means correct "
        "digit in the wrong place, black means not in the answer.");
    infoLayout->Add(overviewText, 0, wxEXPAND | wxALL, 8);

    WrappingText* howToPlay = new WrappingText(infoCard,
        "How to play: Choose a book, then enter the four chapter/verse "
        "digits based on the clue.");
    infoLayout->Add(howToPlay, 0, wxEXPAND | wxALL, 8);

    WrappingText* seedHint = new WrappingText(infoCard,
        "Seed hint: Use the Settings screen to set or randomize a seed for "
        "replayable games.");
    infoLayout->Add(seedHint, 0, wxEXPAND | wxALL, 8);

    m_countdownText = new wxStaticText(infoCard, wxID_ANY, "");
    infoLayout->Add(m_countdownText, 0, wxALL, 8);

    infoCard->SetSizer(infoLayout);
    layout->Add(infoCard, 0, wxEXPAND | wxALL, 10);

    SetSizer(layout);
}

void StartScreen::UpdateCountdown(wxTimerEvent& event) {
    if (m_countdownText) {
        m_countdownText->SetLabel(FormatCountdownToNextLocalMidnight());
    }
}
