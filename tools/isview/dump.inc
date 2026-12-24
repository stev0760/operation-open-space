// isview part 3 of 6: --dump, which writes dump_json.h's summary of NE modules and exits,
// and the messages of a command-line run, which go to standard error instead of a message
// box so that a script never waits on one. Included once, by main.cpp.

namespace {

// A file handle that is either the caller's to close (a file it opened, the console's
// CONOUT$) or the process's (a standard handle, never closed here).
using MaybeOwnedFile = is::platform::MaybeOwnedKernelHandle;

// A standard handle to write to. A GUI program started from a console has none unless it is
// redirected; it then attaches to the parent's console and opens CONOUT$, which the caller
// owns. Empty (false) when there is no console either.
MaybeOwnedFile std_handle(DWORD which) {
    const HANDLE h = GetStdHandle(which);
    if (h != nullptr && h != INVALID_HANDLE_VALUE) return MaybeOwnedFile::borrowed(h);
    // ERROR_ACCESS_DENIED: attached already (an earlier call for the other handle)
    if (!AttachConsole(ATTACH_PARENT_PROCESS) && GetLastError() != ERROR_ACCESS_DENIED) return {};
    return is::platform::UniqueKernelHandle(
        CreateFileW(L"CONOUT$", GENERIC_WRITE, FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr));
}

bool write_all(HANDLE h, const std::string& data) {
    bool ok = true;
    std::size_t done = 0;
    while (ok && done < data.size()) {
        DWORD wrote = 0;
        const DWORD chunk = static_cast<DWORD>(std::min<std::size_t>(data.size() - done, 1u << 20));
        ok = WriteFile(h, data.data() + done, chunk, &wrote, nullptr) && wrote > 0;
        done += wrote;
    }
    return ok;
}

// Writes `data` to the file `out`, or to standard output when `out` is empty.
bool write_output(const std::string& data, const std::wstring& out) {
    MaybeOwnedFile h;
    if (!out.empty())
        h = is::platform::UniqueKernelHandle(CreateFileW(out.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                                                         FILE_ATTRIBUTE_NORMAL, nullptr));
    else
        h = std_handle(STD_OUTPUT_HANDLE);
    if (!h) return false;  // null and INVALID_HANDLE_VALUE are no handle
    return write_all(h.get(), data);  // a file of our own is closed when h ends
}

// "isview: MSG" on standard error, in UTF-8; a message box only when the process has no
// standard error and no console to attach to.
void write_error(const std::wstring& msg) {
    const MaybeOwnedFile h = std_handle(STD_ERROR_HANDLE);
    if (!h) {
        MessageBoxW(nullptr, msg.c_str(), L"isview", MB_ICONERROR);
        return;
    }
    write_all(h.get(), utf8(L"isview: " + msg + L"\n"));
}

// --dump MODULE: one module's summary, or with MODULE "*" an array of every module's.
int run_dump(const std::wstring& which, const std::wstring& out) {
    g.modules = isv::scan_modules(*g.store);
    std::string json;
    if (which == L"*") {
        json = isv::modules_json(g.modules);
    } else {
        const auto name = narrow(which);
        const ModuleInfo* m = name ? find_module(*name) : nullptr;
        if (!m) {
            std::wstring known;
            for (const ModuleInfo& mi : g.modules) known += L" " + widen(mi.name);
            write_error(L"no NE module " + which + L" in " + g.dir.wstring() + L"; modules:" + known);
            return 1;
        }
        json = isv::module_json(*m) + "\n";
    }
    if (!write_output(json, out)) {
        write_error(L"cannot write the summary" + (out.empty() ? L"" : L" to " + out));
        return 1;
    }
    return 0;
}

}  // namespace
