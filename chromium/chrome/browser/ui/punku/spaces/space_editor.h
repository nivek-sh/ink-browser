// Copyright 2026 The Punku Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_PUNKU_SPACES_SPACE_EDITOR_H_
#define CHROME_BROWSER_UI_PUNKU_SPACES_SPACE_EDITOR_H_

#include <string>

#include "base/functional/callback.h"
#include "ui/base/interaction/element_identifier.h"

class BrowserWindowInterface;

namespace punku {

// What the bubble points to: the bar or the button with the spaces.
DECLARE_ELEMENT_IDENTIFIER_VALUE(kSpacesElementId);

// Shows a bubble to choose the name and the icon of a space, and runs
// `accepted` with them. The name can be empty.
void ShowSpaceEditor(BrowserWindowInterface* browser,
                     bool is_new,
                     const std::u16string& name,
                     const std::string& icon,
                     base::OnceCallback<void(const std::u16string&,
                                             const std::string&)> accepted);

}  // namespace punku

#endif  // CHROME_BROWSER_UI_PUNKU_SPACES_SPACE_EDITOR_H_
