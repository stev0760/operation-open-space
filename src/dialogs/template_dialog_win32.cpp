// The common part of the template dialogs (template_dialog_win32.h).
#ifdef _WIN32
#include "dialogs/template_dialog_win32.h"

#include "platform/text_win32.h"

namespace is::dialogs {

TemplateDialog::~TemplateDialog() {
    if (hwnd_ && IsWindow(hwnd_) && !modal_) {
        SetWindowLongPtrW(hwnd_, DWLP_USER, 0);  // no dispatch into a half-destroyed object
        DestroyWindow(hwnd_);
    }
}

void TemplateDialog::make_fonts() {
    normal_ = platform::UniqueFont(CreateFontW(14, 6, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 0x22, L"Arial"));
    bold_ = platform::UniqueFont(CreateFontW(14, 6, 0, 0, 730, 0, 0, 0, 0, 0, 0, 2, 0x22, L"Arial"));
}

void TemplateDialog::set_fonts() {
    for (HWND c = GetWindow(hwnd_, GW_CHILD); c; c = GetWindow(c, GW_HWNDNEXT)) {
        const auto style = static_cast<std::uint32_t>(GetWindowLongW(c, GWL_STYLE));
        SendMessageW(c, WM_SETFONT,
                     reinterpret_cast<WPARAM>(bold_child(platform::window_class_name(c), style) ? bold_.get()
                                                                                                : normal_.get()),
                     TRUE);
        ShowWindow(c, SW_SHOW);
    }
}

void TemplateDialog::end(int result) {
    result_ = result;
    ended_ = true;
    if (modal_) EndDialog(hwnd_, result);
}

void TemplateDialog::set_text(int id, const std::string& s) {
    SetDlgItemTextW(hwnd_, id, platform::widen(s).c_str());
}

void TemplateDialog::add(int id, const std::string& s) {
    SendDlgItemMessageW(hwnd_, id, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(platform::widen(s).c_str()));
}

void TemplateDialog::select(int id, int index) {
    SendDlgItemMessageW(hwnd_, id, CB_SETCURSEL, static_cast<WPARAM>(index), 0);
}

int TemplateDialog::selection(int id) const {
    // A missing control answers 0, as SendDlgItemMessage to no window does.
    if (!GetDlgItem(hwnd_, id)) return 0;
    return static_cast<int>(SendDlgItemMessageW(hwnd_, id, CB_GETCURSEL, 0, 0));
}

}  // namespace is::dialogs
#endif
