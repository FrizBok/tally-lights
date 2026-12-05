// Windows tray icon of the hub (no-op elsewhere): status as tooltip, menu
// to open the web page or the setup page, standby, quit. Keeps Windows from
// sleeping while the hub runs.
#pragma once

#include <functional>
#include <string>

namespace tray {

enum class Action { OpenUi, OpenSetup, ToggleStandby, Quit };

bool begin(std::function<void(Action)> onAction);
// Short status, e.g. "ATEM verbunden, 5 Tallys".
void setStatus(const std::string& text, bool ok, bool standby);
// Handles pending window messages; call every loop.
void pump();
void end();
void openUrl(const std::string& url);

}  // namespace tray
