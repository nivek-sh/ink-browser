// Copyright 2026 The Punku Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_PUNKU_SPACES_SPACE_COMMANDS_H_
#define CHROME_BROWSER_UI_PUNKU_SPACES_SPACE_COMMANDS_H_

namespace punku {

// Commands of the browser, apart from chrome_command_ids.h so as not to rebuild
// everything that includes it. The shortcuts people choose are saved by these
// numbers, so they can't change. They're in a range that
// chrome_command_ids.h doesn't use.
inline constexpr int kNumberedSpaces = 9;
inline constexpr int kSwitchToSpaceCommand = 34500;
inline constexpr int kMoveTabToSpaceCommand = 34510;
inline constexpr int kNextSpaceCommand = 34520;
inline constexpr int kPreviousSpaceCommand = 34521;
inline constexpr int kNewSpaceCommand = 34522;

inline constexpr int kSpaceCommands[] = {
    34500,
    34501,
    34502,
    34503,
    34504,
    34505,
    34506,
    34507,
    34508,
    34510,
    34511,
    34512,
    34513,
    34514,
    34515,
    34516,
    34517,
    34518,
    kNextSpaceCommand,
    kPreviousSpaceCommand,
    kNewSpaceCommand,
};

}  // namespace punku

#endif  // CHROME_BROWSER_UI_PUNKU_SPACES_SPACE_COMMANDS_H_
