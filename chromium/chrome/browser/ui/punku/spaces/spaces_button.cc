// Copyright 2026 The Punku Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/punku/spaces/spaces_button.h"

#include <optional>
#include <utility>

#include "base/functional/bind.h"
#include "base/task/sequenced_task_runner.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/punku/spaces/move_to_space_menu.h"
#include "chrome/browser/ui/punku/spaces/space_editor.h"
#include "chrome/browser/ui/punku/spaces/space_icons.h"
#include "chrome/browser/ui/punku/spaces/spaces_menu.h"
#include "chrome/browser/ui/punku/spaces/spaces_service.h"
#include "chrome/browser/ui/punku/spaces/window_spaces.h"
#include "chrome/browser/ui/views/frame/browser_view.h"
#include "chrome/browser/ui/views/frame/tab_strip_region_view.h"
#include "chrome/browser/ui/views/tabs/dragging/tab_drag_context.h"
#include "chrome/grit/generated_resources.h"
#include "ui/base/l10n/l10n_util.h"
#include "ui/base/menu_source_utils.h"
#include "ui/base/metadata/metadata_impl_macros.h"
#include "ui/base/mojom/menu_source_type.mojom.h"
#include "ui/compositor/layer.h"
#include "ui/menus/simple_menu_model.h"
#include "ui/views/accessibility/view_accessibility.h"
#include "ui/views/animation/ink_drop.h"
#include "ui/views/controls/menu/menu_runner.h"
#include "ui/views/controls/menu/menu_types.h"
#include "ui/views/view_class_properties.h"

namespace punku {

namespace {

// How far from the tab strip, above and below, the tabs that are being dragged
// leave it. It's the same as in the rest of it.
constexpr int kDetachDistance = 15;

}  // namespace

SpacesButton::SpacesButton(BrowserWindowInterface* browser,
                           WindowSpaces* spaces)
    : TabStripControlButton(browser,
                            base::BindRepeating(&SpacesButton::ShowSpaces,
                                                base::Unretained(this)),
                            *GetSpaceIcon(kFirstSpaceIcon).icon),
      SpacesDropTarget(browser, spaces),
      browser_(*browser),
      spaces_(spaces->GetWeakPtr()) {
  SetProperty(views::kElementIdentifierKey, kSpacesElementId);
  // The region view places it over the margin of the tab strip.
  SetProperty(views::kViewIgnoredByLayoutKey, true);
  SetPaintToLayer();
  layer()->SetFillsBoundsOpaquely(false);
  GetViewAccessibility().SetHasPopup(ax::mojom::HasPopup::kMenu);
  changed_subscription_ = spaces->RegisterChanged(base::BindRepeating(
      &SpacesButton::OnSpacesChanged, base::Unretained(this)));
  OnSpacesChanged();
}

SpacesButton::~SpacesButton() = default;

// static
views::View* SpacesButton::AddTo(views::View* parent,
                                 BrowserWindowInterface* browser) {
  SpacesService* const service =
      SpacesServiceFactory::GetForProfile(browser->GetProfile());
  WindowSpaces* const spaces =
      service ? service->GetOrCreate(browser) : nullptr;
  return spaces ? parent->AddChildView(
                      std::make_unique<SpacesButton>(browser, spaces))
                : nullptr;
}

gfx::Rect SpacesButton::GetDropArea() const {
  // It goes up to the tabs, which have a margin.
  gfx::Rect area = GetBoundsInScreen();
  const gfx::Rect tabs = GetDragContext()->GetBoundsInScreen();
  if (area.x() < tabs.x()) {
    area.set_width(tabs.x() - area.x());
  } else {
    area.SetHorizontalBounds(tabs.right(), area.right());
  }
  area.SetVerticalBounds(tabs.y() - kDetachDistance,
                         tabs.bottom() + kDetachDistance);
  return area;
}

bool SpacesButton::HighlightAt(
    const std::optional<gfx::Point>& point_in_screen) {
  const bool highlighted =
      point_in_screen && GetBoundsInScreen().Contains(*point_in_screen);
  views::InkDrop::Get(this)->GetInkDrop()->SetHovered(highlighted);
  return highlighted;
}

base::OnceClosure SpacesButton::TakeTabs(std::vector<tabs::TabHandle> tabs) {
  return base::BindOnce(&SpacesButton::ShowSpacesToMove,
                        weak_factory_.GetWeakPtr(), std::move(tabs));
}

void SpacesButton::ShowSpaces(const ui::Event& event) {
  if (spaces_) {
    ShowMenu(std::make_unique<SpacesMenu>(&browser_.get(), spaces_.get(),
                                          spaces_->active_space(),
                                          SpacesMenu::Order::kMenu),
             ui::GetMenuSourceTypeForEvent(event));
  }
}

void SpacesButton::ShowSpacesToMove(const std::vector<tabs::TabHandle>& tabs) {
  if (spaces_) {
    ShowMenu(
        std::make_unique<MoveToSpaceMenu>(&browser_.get(), spaces_.get(), tabs),
        ui::mojom::MenuSourceType::kMouse);
  }
}

void SpacesButton::ShowMenu(std::unique_ptr<ui::SimpleMenuModel> menu,
                            ui::mojom::MenuSourceType source_type) {
  menu_runner_.reset();
  menu_ = std::move(menu);
  menu_runner_ = std::make_unique<views::MenuRunner>(
      menu_.get(), views::MenuRunner::HAS_MNEMONICS);
  menu_runner_->RunMenuAt(GetWidget(), nullptr, GetAnchorBoundsInScreen(),
                          views::MenuAnchorPosition::kTopLeft, source_type);
}

void SpacesButton::OnSpacesChanged() {
  if (!spaces_) {
    return;
  }
  const SpacesService& service = spaces_->service();
  const size_t index = service.GetIndex(spaces_->active_space()).value_or(0);
  SetVectorIcon(*GetSpaceIcon(service.spaces()[index].icon).icon);
  const std::u16string name = l10n_util::GetStringFUTF16(
      IDS_PUNKU_SPACES_SPACE_ACCNAME, service.GetDisplayName(index));
  SetTooltipText(name);
  GetViewAccessibility().SetName(name);

  // The tab strip may not have followed the model yet, and it can't lay out the
  // tabs until then.
  update_weak_factory_.InvalidateWeakPtrs();
  base::SequencedTaskRunner::GetCurrentDefault()->PostTask(
      FROM_HERE, base::BindOnce(&SpacesButton::UpdateTabStrip,
                                update_weak_factory_.GetWeakPtr()));
}

void SpacesButton::UpdateTabStrip() {
  BrowserView* const browser_view =
      BrowserView::GetBrowserViewForBrowser(&browser_.get());
  TabStripRegionView* const tab_strip =
      browser_view ? browser_view->tab_strip_view() : nullptr;
  // The window may be using the vertical tab strip, which has its own bar.
  if (tab_strip && tab_strip->Contains(this)) {
    // Focusing a group hides the tabs outside of it, so this lays them out
    // again.
    tab_strip->OnTabGroupFocusChanged(std::nullopt, std::nullopt);
  }
}

BEGIN_METADATA(SpacesButton)
END_METADATA

}  // namespace punku
