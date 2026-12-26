// Copyright 2026 The Punku Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_PUNKU_SPACES_SPACE_EDITOR_H_
#define CHROME_BROWSER_UI_PUNKU_SPACES_SPACE_EDITOR_H_

#include "base/functional/callback.h"
#include "ui/base/interaction/element_identifier.h"

class BrowserWindowInterface;

namespace punku {

struct Space;

// What the bubble points to: the bar or the button with the spaces.
DECLARE_ELEMENT_IDENTIFIER_VALUE(kSpacesElementId);

// Shows a bubble to choose the name, the icon and the container of `space`,
// which is a new one if it doesn't have an id, and runs `accepted` with the
// result. The name can be empty.
void ShowSpaceEditor(BrowserWindowInterface* browser,
                     const Space& space,
                     base::OnceCallback<void(const Space&)> accepted);

}  // namespace punku

#endif  // CHROME_BROWSER_UI_PUNKU_SPACES_SPACE_EDITOR_H_
