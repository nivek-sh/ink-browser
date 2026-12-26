// Copyright 2026 The Punku Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_PUNKU_SPACES_SPACES_DROP_TARGET_H_
#define CHROME_BROWSER_UI_PUNKU_SPACES_SPACES_DROP_TARGET_H_

#include <optional>
#include <vector>

#include "base/callback_list.h"
#include "base/functional/callback.h"
#include "base/memory/raw_ref.h"
#include "base/memory/weak_ptr.h"
#include "chrome/browser/ui/views/tabs/dragging/tab_drag_target.h"
#include "components/tabs/public/tab_interface.h"
#include "ui/gfx/geometry/point.h"
#include "ui/gfx/geometry/rect.h"

class BrowserWindowInterface;

namespace punku {

class WindowSpaces;

// Moves the tabs that are dropped on a view with the spaces of a window. While
// they're over it, they stay in the tab strip.
class SpacesDropTarget : public TabDragTarget {
 public:
  SpacesDropTarget(const SpacesDropTarget&) = delete;
  SpacesDropTarget& operator=(const SpacesDropTarget&) = delete;
  ~SpacesDropTarget() override;

  // Returns the one of the window of `browser` for the tabs that are dragged at
  // `point_in_screen`, or null if there isn't any there.
  static SpacesDropTarget* Find(BrowserWindowInterface* browser,
                                const gfx::Point& point_in_screen);

 protected:
  SpacesDropTarget(BrowserWindowInterface* browser, WindowSpaces* spaces);

  // Returns the area, in the screen, where it's the target. It can be larger
  // than what takes the tabs, so that they don't leave the window on their way
  // to it.
  virtual gfx::Rect GetDropArea() const = 0;

  // Highlights what would take the tabs that are dragged at `point_in_screen`,
  // and returns whether there's something. Without a point, nothing would.
  virtual bool HighlightAt(
      const std::optional<gfx::Point>& point_in_screen) = 0;

  // Returns what to do with `tabs`, dropped on what's highlighted, once the
  // drag is over.
  virtual base::OnceClosure TakeTabs(std::vector<tabs::TabHandle> tabs) = 0;

  // Returns the part of the tab strip of the window that has the tabs.
  TabDragContext* GetDragContext() const;

 private:
  // TabDragTarget:
  void OnTabDragEntered() override;
  TabDragContext* OnTabDragUpdated(TabDragTarget::DragController& controller,
                                   const gfx::Point& point_in_screen) override;
  void OnTabDragExited(const gfx::Point& point_in_screen) override;
  void OnTabDragEnded() override;
  bool CanDropTab() override;
  void HandleTabDrop(TabDragTarget::DragController& controller) override;
  base::CallbackListSubscription RegisterWillDestroyCallback(
      base::OnceClosure callback) override;

  void SetHighlight(const std::optional<gfx::Point>& point_in_screen);

  const raw_ref<BrowserWindowInterface> drop_browser_;
  const base::WeakPtr<WindowSpaces> drop_spaces_;
  bool can_drop_ = false;
  base::OnceClosureList will_destroy_callbacks_;
};

}  // namespace punku

#endif  // CHROME_BROWSER_UI_PUNKU_SPACES_SPACES_DROP_TARGET_H_
