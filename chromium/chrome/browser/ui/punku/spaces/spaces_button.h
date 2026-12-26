// Copyright 2026 The Punku Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_PUNKU_SPACES_SPACES_BUTTON_H_
#define CHROME_BROWSER_UI_PUNKU_SPACES_SPACES_BUTTON_H_

#include <memory>
#include <optional>
#include <vector>

#include "base/callback_list.h"
#include "base/memory/raw_ref.h"
#include "base/memory/weak_ptr.h"
#include "chrome/browser/ui/punku/spaces/spaces_drop_target.h"
#include "chrome/browser/ui/views/tabs/tab_strip_control_button.h"
#include "ui/base/metadata/metadata_header_macros.h"

class BrowserWindowInterface;

namespace ui {
class SimpleMenuModel;
}  // namespace ui

namespace views {
class MenuRunner;
}  // namespace views

namespace punku {

class WindowSpaces;

// The active space at the start of a horizontal tab strip, where there isn't
// room for all of them. It opens a menu with the others, also to choose where
// to move the tabs that are dropped on it.
//
// It also makes the tab strip follow when the active space changes. What hides
// the tabs of the others is in its layout.
class SpacesButton : public TabStripControlButton, public SpacesDropTarget {
  METADATA_HEADER(SpacesButton, TabStripControlButton)

 public:
  SpacesButton(BrowserWindowInterface* browser, WindowSpaces* spaces);
  ~SpacesButton() override;

  // Adds one to `parent`, unless the window doesn't have spaces.
  static views::View* AddTo(views::View* parent,
                            BrowserWindowInterface* browser);

 private:
  // SpacesDropTarget:
  gfx::Rect GetDropArea() const override;
  bool HighlightAt(const std::optional<gfx::Point>& point_in_screen) override;
  base::OnceClosure TakeTabs(std::vector<tabs::TabHandle> tabs) override;

  void ShowSpaces(const ui::Event& event);
  void ShowSpacesToMove(const std::vector<tabs::TabHandle>& tabs);
  void ShowMenu(std::unique_ptr<ui::SimpleMenuModel> menu,
                ui::mojom::MenuSourceType source_type);
  void OnSpacesChanged();
  void UpdateTabStrip();

  const raw_ref<BrowserWindowInterface> browser_;
  const base::WeakPtr<WindowSpaces> spaces_;
  std::unique_ptr<ui::SimpleMenuModel> menu_;
  std::unique_ptr<views::MenuRunner> menu_runner_;
  base::CallbackListSubscription changed_subscription_;
  // For what waits for the tab strip to follow the model.
  base::WeakPtrFactory<SpacesButton> update_weak_factory_{this};
  base::WeakPtrFactory<SpacesButton> weak_factory_{this};
};

}  // namespace punku

#endif  // CHROME_BROWSER_UI_PUNKU_SPACES_SPACES_BUTTON_H_
