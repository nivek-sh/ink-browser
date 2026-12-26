// Copyright 2026 The Punku Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/punku/spaces/spaces_drop_target.h"

#include <utility>

#include "base/functional/bind.h"
#include "base/location.h"
#include "base/task/sequenced_task_runner.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/punku/spaces/space_editor.h"
#include "chrome/browser/ui/punku/spaces/spaces_bar.h"
#include "chrome/browser/ui/punku/spaces/spaces_button.h"
#include "chrome/browser/ui/punku/spaces/window_spaces.h"
#include "chrome/browser/ui/views/frame/browser_view.h"
#include "chrome/browser/ui/views/frame/tab_strip_region_view.h"
#include "chrome/browser/ui/views/interaction/browser_elements_views.h"
#include "chrome/browser/ui/views/tabs/dragging/drag_session_data.h"
#include "chrome/browser/ui/views/tabs/dragging/tab_drag_controller.h"
#include "ui/views/view_utils.h"

namespace punku {

namespace {

std::vector<tabs::TabHandle> GetDraggedTabs(
    const TabDragTarget::DragController& controller,
    bool only_pinned) {
  std::vector<tabs::TabHandle> tabs;
  for (const TabDragData& dragged :
       controller.GetSessionData().tab_drag_data_) {
    // The headers of groups are dragged like tabs, along with theirs.
    if (!dragged.is_group_header && dragged.contents &&
        (dragged.pinned_at_start || !only_pinned)) {
      tabs.push_back(
          tabs::TabInterface::GetFromContents(dragged.contents)->GetHandle());
    }
  }
  return tabs;
}

}  // namespace

SpacesDropTarget::SpacesDropTarget(BrowserWindowInterface* browser,
                                   WindowSpaces* spaces)
    : drop_browser_(*browser), drop_spaces_(spaces->GetWeakPtr()) {}

SpacesDropTarget::~SpacesDropTarget() {
  will_destroy_callbacks_.Notify();
}

// static
SpacesDropTarget* SpacesDropTarget::Find(BrowserWindowInterface* browser,
                                         const gfx::Point& point_in_screen) {
  views::View* const view = BrowserElementsViews::From(browser)->GetView(
      kSpacesElementId, /*require_visible=*/true);
  SpacesDropTarget* target = views::AsViewClass<SpacesBar>(view);
  if (!target) {
    target = views::AsViewClass<SpacesButton>(view);
  }
  return target && target->GetDropArea().Contains(point_in_screen) ? target
                                                                   : nullptr;
}

TabDragContext* SpacesDropTarget::GetDragContext() const {
  return BrowserView::GetBrowserViewForBrowser(&drop_browser_.get())
      ->tab_strip_view()
      ->GetDragContext();
}

void SpacesDropTarget::OnTabDragEntered() {}

TabDragContext* SpacesDropTarget::OnTabDragUpdated(
    TabDragTarget::DragController& controller,
    const gfx::Point& point_in_screen) {
  // Tabs from another window have to get to this one first.
  TabDragContext* const context = GetDragContext();
  const bool can_move =
      controller.GetAttachedContext() == context && drop_spaces_;
  SetHighlight(can_move ? std::make_optional(point_in_screen) : std::nullopt);
  return context;
}

void SpacesDropTarget::OnTabDragExited(const gfx::Point& point_in_screen) {
  SetHighlight(std::nullopt);
}

void SpacesDropTarget::OnTabDragEnded() {
  SetHighlight(std::nullopt);
}

bool SpacesDropTarget::CanDropTab() {
  return can_drop_;
}

void SpacesDropTarget::HandleTabDrop(
    TabDragTarget::DragController& controller) {
  // The tabs may have been unpinned on their way here, over the rest of the tab
  // strip. The pins of another window are regular tabs in this one.
  std::vector<tabs::TabHandle> pins;
  if (TabDragController::GetSourceContext() == GetDragContext()) {
    pins = GetDraggedTabs(controller, /*only_pinned=*/true);
  }
  base::SequencedTaskRunner::GetCurrentDefault()->PostTask(
      FROM_HERE,
      base::BindOnce(&WindowSpaces::RestorePins, drop_spaces_, std::move(pins))
          .Then(TakeTabs(GetDraggedTabs(controller, /*only_pinned=*/false))));
}

base::CallbackListSubscription SpacesDropTarget::RegisterWillDestroyCallback(
    base::OnceClosure callback) {
  return will_destroy_callbacks_.Add(std::move(callback));
}

void SpacesDropTarget::SetHighlight(
    const std::optional<gfx::Point>& point_in_screen) {
  can_drop_ = HighlightAt(point_in_screen);
}

}  // namespace punku
