#include "BibirbleWindow.h"
#include "loading_dialog.h"
#include "PersistenceManager.h"
#include "Updater.h"
#include <wx/wx.h>

class BibirbleApp : public wxApp {
public:
    bool OnInit() override {
        SetAppName("Bibirble");
        // The program the last update replaced (see src/Updater.h).
        Updater::CleanUpOldVersion();

        // Load the player's Bible version behind a small progress dialog; the
        // window takes the loaded verses over instead of parsing them again.
        PersistenceManager prefs;
        prefs.Load();
        LoadingDialog dlg(nullptr, prefs.GetBibleVersion());
        dlg.ShowModal();
        if (!dlg.FoundFile()) {
            wxMessageBox(
                "Could not find or read bible_sections.json. The app will start, but no data will be loaded.",
                "Warning", wxOK | wxICON_WARNING);
        }

        BibirbleWindow* frame = new BibirbleWindow(nullptr, dlg.TakeData());
        frame->Show();
        return true;
    }
};

// Generates the right entry point per platform (WinMain on Windows, so no
// console window opens alongside the game).
wxIMPLEMENT_APP(BibirbleApp);
