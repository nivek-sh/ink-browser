// Copyright 2026 The Punku Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_PUNKU_SPACES_SPACE_ACCELERATORS_H_
#define CHROME_BROWSER_UI_PUNKU_SPACES_SPACE_ACCELERATORS_H_

#include "build/build_config.h"
// The target of accelerator_table.cc, which this is for, depends on this one.
#include "chrome/browser/ui/accelerator_table.h"  // nogncheck
#include "chrome/browser/ui/punku/spaces/space_commands.h"
#include "ui/events/event_constants.h"
#include "ui/events/keycodes/keyboard_codes.h"

namespace punku {

#if BUILDFLAG(IS_WIN)
// Alt with a number selects a tab on Linux, and types a character on macOS.
inline constexpr AcceleratorMapping kSpaceAccelerators[] = {
    {ui::VKEY_1, ui::EF_ALT_DOWN, kSwitchToSpaceCommand},
    {ui::VKEY_2, ui::EF_ALT_DOWN, kSwitchToSpaceCommand + 1},
    {ui::VKEY_3, ui::EF_ALT_DOWN, kSwitchToSpaceCommand + 2},
    {ui::VKEY_4, ui::EF_ALT_DOWN, kSwitchToSpaceCommand + 3},
    {ui::VKEY_5, ui::EF_ALT_DOWN, kSwitchToSpaceCommand + 4},
    {ui::VKEY_6, ui::EF_ALT_DOWN, kSwitchToSpaceCommand + 5},
    {ui::VKEY_7, ui::EF_ALT_DOWN, kSwitchToSpaceCommand + 6},
    {ui::VKEY_8, ui::EF_ALT_DOWN, kSwitchToSpaceCommand + 7},
    {ui::VKEY_9, ui::EF_ALT_DOWN, kSwitchToSpaceCommand + 8},
    {ui::VKEY_1, ui::EF_ALT_DOWN | ui::EF_SHIFT_DOWN, kMoveTabToSpaceCommand},
    {ui::VKEY_2, ui::EF_ALT_DOWN | ui::EF_SHIFT_DOWN,
     kMoveTabToSpaceCommand + 1},
    {ui::VKEY_3, ui::EF_ALT_DOWN | ui::EF_SHIFT_DOWN,
     kMoveTabToSpaceCommand + 2},
    {ui::VKEY_4, ui::EF_ALT_DOWN | ui::EF_SHIFT_DOWN,
     kMoveTabToSpaceCommand + 3},
    {ui::VKEY_5, ui::EF_ALT_DOWN | ui::EF_SHIFT_DOWN,
     kMoveTabToSpaceCommand + 4},
    {ui::VKEY_6, ui::EF_ALT_DOWN | ui::EF_SHIFT_DOWN,
     kMoveTabToSpaceCommand + 5},
    {ui::VKEY_7, ui::EF_ALT_DOWN | ui::EF_SHIFT_DOWN,
     kMoveTabToSpaceCommand + 6},
    {ui::VKEY_8, ui::EF_ALT_DOWN | ui::EF_SHIFT_DOWN,
     kMoveTabToSpaceCommand + 7},
    {ui::VKEY_9, ui::EF_ALT_DOWN | ui::EF_SHIFT_DOWN,
     kMoveTabToSpaceCommand + 8},
};
#endif  // BUILDFLAG(IS_WIN)

}  // namespace punku

#endif  // CHROME_BROWSER_UI_PUNKU_SPACES_SPACE_ACCELERATORS_H_
