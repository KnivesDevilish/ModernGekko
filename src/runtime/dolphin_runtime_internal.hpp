#pragma once

#include <memory>
#include <string>

class BootSessionData;

namespace PowerPC {
enum class CPUCore;
}

namespace moderngekko {
enum class AspectRatio;
}

namespace moderngekko::detail {
void SetExternalUICommon(bool external);
// Writes the picture shape into Dolphin's settings (custom_width and
// custom_height for AspectRatio::Custom). Netplay calls it before the lobby
// so the host shares its 16:9 / 4:3 choice with every player. bordered: a
// 4:3 game keeps its own shape, with bars beside it for a border (game
// borders, graphics.border_id), instead of filling the window.
void ApplyAspectRatio(AspectRatio aspect_ratio, int custom_width = 16,
                      int custom_height = 9, bool bordered = false);
// The Dolphin picture mode of a shape: AspectMode's.
int AspectModeOf(AspectRatio aspect_ratio, bool bordered);
// The CPU core this process runs, from MODERNGEKKO_STATICRECOMP (the runner
// sets it from config.ini). Netplay gives the host's core to every player.
PowerPC::CPUCore SelectedCPUCore();
void SetBootSessionData(std::unique_ptr<BootSessionData> boot_session_data);
// The device GameCube port `port` (0 for GCPad1) reads now: its profile's, or
// a connected gamepad in place of one that isn't connected (see
// EffectivePadDevices in game_menu_controls.hpp). profile_device comes back
// unchanged while no runtime looks after the ports.
std::string EffectivePadDevice(int port, const std::string &profile_device);
} // namespace moderngekko::detail
