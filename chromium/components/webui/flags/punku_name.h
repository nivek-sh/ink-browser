// Copyright 2026 The Punku Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#ifndef COMPONENTS_WEBUI_FLAGS_PUNKU_NAME_H_
#define COMPONENTS_WEBUI_FLAGS_PUNKU_NAME_H_

#include <string>
#include <string_view>

#include "base/strings/string_util.h"

namespace flags_ui {

// Returns a text of the flags page with Punku's name in the place of Helium's.
// These texts are written in the code, so tools/grit/grit/punku_name.py, which
// does the same with the rest of the browser's, never sees them.
inline std::string WithPunkuName(std::string_view text) {
  std::string result(text);
  base::ReplaceSubstringsAfterOffset(&result, 0, "Helium", "Punku");
  return result;
}

}  // namespace flags_ui

#endif  // COMPONENTS_WEBUI_FLAGS_PUNKU_NAME_H_
