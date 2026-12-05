// Windows tray icon (Shell_NotifyIcon) on a hidden message window.
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>

#include "tray.h"

namespace tray {
namespace {

constexpr UINT kTrayMessage = WM_APP + 1;
constexpr UINT kIconId = 1;
HWND window = nullptr;
NOTIFYICONDATAW icon{};
std::function<void(Action)> handler;
bool standbyChecked = false;

std::wstring widen(const std::string& s) {
  if (s.empty()) return std::wstring();
  const int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
  std::wstring w(static_cast<std::size_t>(n), L'\0');
  MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, &w[0], n);
  w.resize(static_cast<std::size_t>(n - 1));
  return w;
}

void showMenu() {
  HMENU menu = CreatePopupMenu();
  AppendMenuW(menu, MF_STRING, 1, L"Oberfläche öffnen");
  AppendMenuW(menu, MF_STRING, 2, L"Tally einrichten (USB)");
  AppendMenuW(menu, MF_STRING | (standbyChecked ? MF_CHECKED : 0), 3, L"Standby (keine Tally-Signale)");
  AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
  AppendMenuW(menu, MF_STRING, 4, L"Beenden");
  POINT p;
  GetCursorPos(&p);
  SetForegroundWindow(window);
  const UINT cmd = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON, p.x, p.y, 0,
                                  window, nullptr);
  DestroyMenu(menu);
  if (!handler) return;
  switch (cmd) {
    case 1: handler(Action::OpenUi); break;
    case 2: handler(Action::OpenSetup); break;
    case 3: handler(Action::ToggleStandby); break;
    case 4: handler(Action::Quit); break;
    default: break;
  }
}

LRESULT CALLBACK windowProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
  if (msg == kTrayMessage) {
    const UINT event = LOWORD(lp);
    if (event == WM_RBUTTONUP || event == WM_CONTEXTMENU) showMenu();
    if (event == WM_LBUTTONDBLCLK && handler) handler(Action::OpenUi);
    return 0;
  }
  if (msg == WM_QUERYENDSESSION) return TRUE;
  if (msg == WM_ENDSESSION && wp && handler) handler(Action::Quit);
  return DefWindowProcW(hwnd, msg, wp, lp);
}

}  // namespace

bool begin(std::function<void(Action)> onAction) {
  handler = std::move(onAction);
  // Keep the PC awake while tallies depend on it (display may still sleep).
  SetThreadExecutionState(ES_CONTINUOUS | ES_SYSTEM_REQUIRED);
  WNDCLASSW wc{};
  wc.lpfnWndProc = windowProc;
  wc.hInstance = GetModuleHandleW(nullptr);
  wc.lpszClassName = L"TallyHubTray";
  RegisterClassW(&wc);
  window = CreateWindowW(wc.lpszClassName, L"Tally-Hub", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr,
                         wc.hInstance, nullptr);
  if (window == nullptr) return false;
  icon.cbSize = sizeof icon;
  icon.hWnd = window;
  icon.uID = kIconId;
  icon.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
  icon.uCallbackMessage = kTrayMessage;
  icon.hIcon = LoadIconW(nullptr, MAKEINTRESOURCEW(32512));  // IDI_APPLICATION
  lstrcpynW(icon.szTip, L"Tally-Hub startet", ARRAYSIZE(icon.szTip));
  return Shell_NotifyIconW(NIM_ADD, &icon) != FALSE;
}

void setStatus(const std::string& text, bool ok, bool standby) {
  if (window == nullptr) return;
  standbyChecked = standby;
  const std::wstring tip = L"Tally-Hub: " + widen(text);
  lstrcpynW(icon.szTip, tip.c_str(), ARRAYSIZE(icon.szTip));
  // Warning sign while the mixer is not connected or in standby.
  icon.hIcon = LoadIconW(nullptr, MAKEINTRESOURCEW(ok && !standby ? 32512 : 32515));
  icon.uFlags = NIF_ICON | NIF_TIP;
  Shell_NotifyIconW(NIM_MODIFY, &icon);
}

void pump() {
  MSG msg;
  while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
    TranslateMessage(&msg);
    DispatchMessageW(&msg);
  }
}

void end() {
  if (window != nullptr) {
    Shell_NotifyIconW(NIM_DELETE, &icon);
    DestroyWindow(window);
    window = nullptr;
  }
  SetThreadExecutionState(ES_CONTINUOUS);
}

void openUrl(const std::string& url) {
  ShellExecuteW(nullptr, L"open", widen(url).c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

}  // namespace tray
