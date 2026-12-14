#include "shell_reveal.h"
#include <windows.h>

#include <objbase.h>
#include <shellapi.h>
#include <shlobj.h>

/* シェルの呼び出しは STA の COM を前提にする。主窓のスレッドが既に別の形で初期化していれば、
 * そのまま使う（リンクを開く道と同じ・web_link_adapter）。 */
static bool begin_com(HRESULT *_Nonnull initialized)
{
    *initialized = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    return SUCCEEDED(*initialized) || *initialized == RPC_E_CHANGED_MODE;
}

static void end_com(HRESULT initialized)
{
    if (SUCCEEDED(initialized))
        CoUninitialize();
}

enum reveal_outcome shell_reveal_select(const wchar_t *_Nonnull path)
{
    HRESULT initialized = S_OK;
    if (!begin_com(&initialized))
        return REVEAL_UNAVAILABLE;
    PIDLIST_ABSOLUTE item = ILCreateFromPathW(path);
    enum reveal_outcome outcome = REVEAL_UNAVAILABLE;
    if (item != nullptr)
    {
        /* 子を渡さずに item そのものを渡すと、親のフォルダーを開いて item を選ぶ。 */
        if (SUCCEEDED(SHOpenFolderAndSelectItems(item, 0, nullptr, 0)))
            outcome = REVEAL_SHOWN;
        ILFree(item);
    }
    end_com(initialized);
    return outcome;
}

enum reveal_outcome shell_reveal_open(const wchar_t *_Nonnull path)
{
    HRESULT initialized = S_OK;
    if (!begin_com(&initialized))
        return REVEAL_UNAVAILABLE;
    SHELLEXECUTEINFOW request = {.cbSize = sizeof request,
                                 .fMask = SEE_MASK_FLAG_NO_UI,
                                 .lpVerb = L"explore",
                                 .lpFile = path,
                                 .nShow = SW_SHOWNORMAL};
    BOOL opened = ShellExecuteExW(&request);
    end_com(initialized);
    return opened ? REVEAL_SHOWN : REVEAL_UNAVAILABLE;
}
