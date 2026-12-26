// Copyright 2026 The Punku Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_PUNKU_SPACES_SPACE_ICONS_H_
#define CHROME_BROWSER_UI_PUNKU_SPACES_SPACE_ICONS_H_

#include <string>
#include <string_view>
#include <vector>

#include "base/containers/span.h"
#include "base/memory/raw_ref.h"

namespace gfx {
struct VectorIcon;
}  // namespace gfx

namespace punku {

struct SpaceIcon {
  // Saved with the spaces, so it can't change.
  std::string_view id;
  const raw_ref<const gfx::VectorIcon> icon;
  // The message with its name.
  int name;
};

// The icon of the space that every profile starts with.
inline constexpr char kFirstSpaceIcon[] = "home";

base::span<const SpaceIcon> GetSpaceIcons();

// Returns the icon with `id`, or the first one if there isn't any.
const SpaceIcon& GetSpaceIcon(std::string_view id);

// Returns the id of the first icon that isn't in `used`, to suggest it.
std::string GetUnusedSpaceIcon(const std::vector<std::string>& used);

}  // namespace punku

#endif  // CHROME_BROWSER_UI_PUNKU_SPACES_SPACE_ICONS_H_
