// Copyright 2026 The Punku Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_PUNKU_SPACES_SPACES_BAR_H_
#define CHROME_BROWSER_UI_PUNKU_SPACES_SPACES_BAR_H_

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "base/callback_list.h"
#include "base/memory/raw_ptr.h"
#include "base/memory/raw_ref.h"
#include "base/memory/weak_ptr.h"
#include "chrome/browser/ui/punku/spaces/spaces_drop_target.h"
#include "ui/base/metadata/metadata_header_macros.h"
#include "ui/views/context_menu_controller.h"
#include "ui/views/view.h"

class BrowserWindowInterface;
class ExpandOnHoverLock;

namespace views {
class MenuRunner;
}  // namespace views

namespace punku {

class SpaceButton;
class SpacesMenu;
class WindowSpaces;

// The spaces at the foot of the vertical tab strip: the active one with its
// name, the others with just their icon, and a button to add one. When the tab
// strip is collapsed, they're in a column. Tabs can be dropped on them.
//
// It also hides the tabs of the other spaces from the tab strip.
class SpacesBar : public views::View,
                  public views::ContextMenuController,
                  public SpacesDropTarget {
  METADATA_HEADER(SpacesBar, views::View)

 public:
  SpacesBar(BrowserWindowInterface* browser, WindowSpaces* spaces);
  ~SpacesBar() override;

  // Adds one at the end of `parent`, unless the window doesn't have spaces.
  static views::View* AddTo(views::View* parent,
                            BrowserWindowInterface* browser);

  // views::View:
  gfx::Size CalculatePreferredSize(
      const views::SizeBounds& available_size) const override;
  void Layout(PassKey) override;

 private:
  // views::ContextMenuController:
  void ShowContextMenuForViewImpl(
      views::View* source,
      const gfx::Point& point,
      ui::mojom::MenuSourceType source_type) override;

  // SpacesDropTarget:
  gfx::Rect GetDropArea() const override;
  bool HighlightAt(const std::optional<gfx::Point>& point_in_screen) override;
  base::OnceClosure TakeTabs(std::vector<tabs::TabHandle> tabs) override;

  void OnSpacesChanged();
  void OnMenuClosed();
  void SetStacked(bool stacked);

  void UpdateButtons();
  void UpdateTabs();
  void UpdateTabsSoon();

  // Returns how many buttons fit in each row, for a bar that's `width` wide.
  int GetColumns(int width) const;

  const raw_ref<BrowserWindowInterface> browser_;
  const base::WeakPtr<WindowSpaces> spaces_;
  bool stacked_ = false;

  // One for each space.
  std::vector<raw_ptr<SpaceButton>> buttons_;
  raw_ptr<SpaceButton> new_space_button_ = nullptr;
  // The one that would take the tabs that are being dragged.
  raw_ptr<SpaceButton> drop_button_ = nullptr;

  std::unique_ptr<SpacesMenu> menu_;
  std::unique_ptr<views::MenuRunner> menu_runner_;
  // Keeps a collapsed tab strip that the pointer has expanded as it is.
  std::unique_ptr<ExpandOnHoverLock> tab_strip_lock_;

  base::CallbackListSubscription changed_subscription_;
  base::CallbackListSubscription collapse_subscription_;
  base::CallbackListSubscription mode_subscription_;
  base::WeakPtrFactory<SpacesBar> weak_factory_{this};
};

}  // namespace punku

#endif  // CHROME_BROWSER_UI_PUNKU_SPACES_SPACES_BAR_H_
