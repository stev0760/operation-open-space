// The common part of the dialogs built from an ENG_LANG.DLL template (AssetStore::dialog_template):
// the window, the two fonts, the end, the INI writes and the calls to the controls that every
// procedure makes. How a dialog opens and what its procedure does is the derived class's:
// dialogs_win32.h Dialog, audio_options_win32.h OptionsDialogBase. Win32 only.
#pragma once

#ifdef _WIN32
#include <windows.h>

#include <cstdint>
#include <string>
#include <vector>

#include "base/dialog_door.h"
#include "dialogs/rules.h"
#include "platform/handles_win32.h"

namespace is::dialogs {

// The INI writes of a dialog, in order, as they happened (for the logs and the tests).
using WriteLog = std::vector<IniWrite>;

class TemplateDialog : public ModalDialog {
public:
    explicit TemplateDialog(std::uint16_t template_id) : template_(template_id) {}
    // Destroys the window of a modeless dialog; a modal one is gone when run_modal returns.
    ~TemplateDialog() override;
    TemplateDialog(const TemplateDialog&) = delete;
    TemplateDialog& operator=(const TemplateDialog&) = delete;

    int dialog_id() const override { return template_; }
    HWND hwnd() const { return hwnd_; }
    // The EndDialog result, and whether the procedure ended the dialog.
    int result() const override { return result_; }
    bool ended() const override { return ended_; }
    const WriteLog& writes() const { return writes_; }

protected:
    // ISPACE.DLL seg9:0x29c0: CreateFont(14, 6, 0, 0, weight, 0, 0, 0, 0, 0, 0, 2, 0x22, "Arial")
    // with weights 0 and 730 [BYTES ISPACE.DLL seg9:0x29e8 seg9:0x2a0f].
    void make_fonts();
    // ISPACE.DLL seg10:0x602a(hDlg, 0): the bold font to push buttons, the normal one to the rest,
    // and every child shown.
    void set_fonts();
    void end(int result);
    void set_text(int id, const std::string& cp1252);
    void add(int id, const std::string& cp1252);  // CB_ADDSTRING
    void select(int id, int index);               // CB_SETCURSEL
    int selection(int id) const;                  // CB_GETCURSEL; 0 for a missing control

    std::uint16_t template_ = 0;
    HWND hwnd_ = nullptr;
    // make_fonts' two, given to the controls with WM_SETFONT: owned here, so they outlive the
    // controls (they go after the destructor's body).
    platform::UniqueFont normal_, bold_;
    int result_ = 0;
    bool ended_ = false;
    bool modal_ = false;
    WriteLog writes_;
};

}  // namespace is::dialogs
#endif
