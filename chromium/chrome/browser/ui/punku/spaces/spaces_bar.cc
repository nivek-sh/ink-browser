// Copyright 2026 The Punku Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/punku/spaces/spaces_bar.h"

#include <algorithm>
#include <map>
#include <utility>

#include "base/functional/bind.h"
#include "base/task/sequenced_task_runner.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/color/chrome_color_id.h"
#include "chrome/browser/ui/layout_constants.h"
#include "chrome/browser/ui/punku/spaces/space_editor.h"
#include "chrome/browser/ui/punku/spaces/space_icons.h"
#include "chrome/browser/ui/punku/spaces/spaces_menu.h"
#include "chrome/browser/ui/punku/spaces/spaces_service.h"
#include "chrome/browser/ui/punku/spaces/window_spaces.h"
#include "chrome/browser/ui/tabs/tab_strip_model.h"
#include "chrome/browser/ui/tabs/vertical_tab_strip_state_controller.h"
#include "chrome/browser/ui/views/frame/browser_view.h"
#include "chrome/browser/ui/views/frame/tab_strip_region_view.h"
#include "chrome/browser/ui/views/tabs/common/pinned_tab_container_view.h"
#include "chrome/browser/ui/views/tabs/common/split_tab_view.h"
#include "chrome/browser/ui/views/tabs/common/unpinned_tab_container_view.h"
#include "chrome/browser/ui/views/tabs/shared/tab_strip_flat_edge_button.h"
#include "chrome/grit/generated_resources.h"
#include "components/vector_icons/vector_icons.h"
#include "ui/accessibility/ax_enums.mojom.h"
#include "ui/base/l10n/l10n_util.h"
#include "ui/base/metadata/metadata_impl_macros.h"
#include "ui/base/models/image_model.h"
#include "ui/base/mojom/menu_source_type.mojom.h"
#include "ui/gfx/geometry/insets.h"
#include "ui/gfx/geometry/rect.h"
#include "ui/views/accessibility/view_accessibility.h"
#include "ui/views/animation/ink_drop.h"
#include "ui/views/controls/menu/menu_runner.h"
#include "ui/views/controls/menu/menu_types.h"
#include "ui/views/view_class_properties.h"
#include "ui/views/view_utils.h"

namespace punku {

namespace {

constexpr int kGap = 2;
constexpr int kLabelPadding = 6;
// The active space needs this much more than its icon to show its name.
constexpr int kMinLabelWidth = 36;

int GetButtonSize() {
  return GetLayoutConstant(
      LayoutConstant::kVerticalTabStripTopContainerButtonSize);
}

}  // namespace

// Looks like the other buttons of the tab strip, but only the active space has
// a background. The one that tabs are dragged over looks like the pointer were
// on it.
class SpaceButton : public TabStripFlatEdgeButton {
  METADATA_HEADER(SpaceButton, TabStripFlatEdgeButton)

 public:
  explicit SpaceButton(const gfx::VectorIcon& icon) {
    SetCornerRadius(
        GetLayoutConstant(LayoutConstant::kVerticalTabCornerRadius));
    SetHorizontalAlignment(gfx::ALIGN_CENTER);
    SetImageLabelSpacing(kLabelPadding);
    SetLabelInsets(gfx::Insets::VH(0, kLabelPadding), gfx::Insets());
    SetShouldShowLabel(true);
    UpdateIcon(ui::ImageModel::FromVectorIcon(icon));
    UpdateColors();
  }

  void Update(const Space& space, const std::u16string& name, bool active) {
    space_ = space.id;
    active_ = active;
    UpdateIcon(ui::ImageModel::FromVectorIcon(*GetSpaceIcon(space.icon).icon));
    UpdateColors();
    SetLabelText(name);
    SetTooltipText(name);
    GetViewAccessibility().SetName(name);
    GetViewAccessibility().SetRole(ax::mojom::Role::kRadioButton);
    GetViewAccessibility().SetCheckedState(
        active ? ax::mojom::CheckedState::kTrue
               : ax::mojom::CheckedState::kFalse);
  }

  void SetHighlighted(bool highlighted) {
    highlighted_ = highlighted;
    UpdateColors();
    views::InkDrop::Get(this)->GetInkDrop()->SetHovered(highlighted);
  }

  const std::string& space() const { return space_; }
  bool active() const { return active_; }

 private:
  void UpdateColors() {
    SetForegroundColorId(active_ || highlighted_
                             ? kColorNewTabButtonCRForegroundFrameActive
                             : kColorToolbarButtonIconDisabled);
    SetPaintTransparent(!active_);
  }

  std::string space_;
  bool active_ = false;
  bool highlighted_ = false;
};

BEGIN_METADATA(SpaceButton)
END_METADATA

SpacesBar::SpacesBar(BrowserWindowInterface* browser, WindowSpaces* spaces)
    : SpacesDropTarget(browser, spaces),
      browser_(*browser),
      spaces_(spaces->GetWeakPtr()) {
  SetProperty(views::kElementIdentifierKey, kSpacesElementId);
  GetViewAccessibility().SetRole(ax::mojom::Role::kToolbar);
  GetViewAccessibility().SetName(
      l10n_util::GetStringUTF16(IDS_PUNKU_SPACES_ACCNAME));

  new_space_button_ =
      AddChildView(std::make_unique<SpaceButton>(vector_icons::kAdd2Icon));
  new_space_button_->SetCallback(base::BindRepeating(
      [](SpacesBar* bar) {
        if (bar->spaces_) {
          bar->spaces_->ShowNewSpaceEditor();
        }
      },
      base::Unretained(this)));
  const std::u16string new_space =
      l10n_util::GetStringUTF16(IDS_PUNKU_SPACES_NEW_TITLE);
  new_space_button_->SetTooltipText(new_space);
  new_space_button_->GetViewAccessibility().SetName(new_space);

  auto* const tab_strip_state =
      tabs::VerticalTabStripStateController::From(browser);
  const auto on_collapse_changed = base::BindRepeating(
      [](SpacesBar* bar, tabs::VerticalTabStripCollapseState state) {
        bar->SetStacked(state !=
                        tabs::VerticalTabStripCollapseState::kExpanded);
      },
      base::Unretained(this));
  on_collapse_changed.Run(tab_strip_state->GetCollapseState());
  collapse_subscription_ =
      tab_strip_state->RegisterOnCollapseChanged(on_collapse_changed);
  // The vertical tab strip makes new views every time it replaces the
  // horizontal one.
  mode_subscription_ =
      tab_strip_state->RegisterOnModeChanged(base::BindRepeating(
          [](SpacesBar* bar, tabs::VerticalTabStripStateController*) {
            bar->UpdateTabsSoon();
          },
          base::Unretained(this)));

  changed_subscription_ = spaces->RegisterChanged(
      base::BindRepeating(&SpacesBar::OnSpacesChanged, base::Unretained(this)));
  OnSpacesChanged();
}

SpacesBar::~SpacesBar() = default;

// static
views::View* SpacesBar::AddTo(views::View* parent,
                              BrowserWindowInterface* browser) {
  SpacesService* const service =
      SpacesServiceFactory::GetForProfile(browser->GetProfile());
  WindowSpaces* const spaces =
      service ? service->GetOrCreate(browser) : nullptr;
  if (!spaces) {
    return nullptr;
  }
  auto bar = std::make_unique<SpacesBar>(browser, spaces);
  const int padding =
      GetLayoutConstant(LayoutConstant::kVerticalTabStripHorizontalPadding);
  bar->SetProperty(views::kMarginsKey,
                   gfx::Insets::TLBR(kGap, padding, 0, padding));
  return parent->AddChildView(std::move(bar));
}

gfx::Size SpacesBar::CalculatePreferredSize(
    const views::SizeBounds& available_size) const {
  const int size = GetButtonSize();
  const int count = buttons_.size() + 1;
  const int columns =
      available_size.width().is_bounded()
          ? std::min(GetColumns(available_size.width().value()), count)
          : count;
  const int rows = (count + columns - 1) / columns;
  return gfx::Size(columns * (size + kGap) - kGap, rows * (size + kGap) - kGap);
}

void SpacesBar::Layout(PassKey) {
  const int size = GetButtonSize();
  const int count = buttons_.size() + 1;
  const int columns = GetColumns(width());

  // The active space takes the width that the others leave, for its name.
  const int extra = width() - (count * (size + kGap) - kGap);
  const bool show_name = !stacked_ && extra >= kMinLabelWidth;
  // A collapsed tab strip only has room for a column, which fills it.
  const int cell_width = columns == 1 ? width() : size;

  int x = 0;
  int y = 0;
  int column = 0;
  for (views::View* button : children()) {
    int button_width = cell_width;
    if (show_name && button != new_space_button_ &&
        views::AsViewClass<SpaceButton>(button)->active()) {
      button_width += extra;
    }
    if (column == columns) {
      column = 0;
      x = 0;
      y += size + kGap;
    }
    button->SetBounds(x, y, button_width, size);
    x += button_width + kGap;
    ++column;
  }
}

void SpacesBar::ShowContextMenuForViewImpl(
    views::View* source,
    const gfx::Point& point,
    ui::mojom::MenuSourceType source_type) {
  if (!spaces_) {
    return;
  }
  menu_runner_.reset();
  menu_ = std::make_unique<SpacesMenu>(
      &browser_.get(), spaces_.get(),
      views::AsViewClass<SpaceButton>(source)->space(),
      stacked_ ? SpacesMenu::Order::kColumn : SpacesMenu::Order::kRow);
  menu_runner_ = std::make_unique<views::MenuRunner>(
      menu_.get(), views::MenuRunner::CONTEXT_MENU,
      base::BindRepeating(&SpacesBar::OnMenuClosed, base::Unretained(this)));
  tab_strip_lock_ =
      BrowserView::GetBrowserViewForBrowser(&browser_.get())
          ->tab_strip_view()
          ->GetExpandOnHoverLock(ExpandOnHoverLockType::kKeepCurrentState);
  menu_runner_->RunMenuAt(GetWidget(), nullptr, gfx::Rect(point, gfx::Size()),
                          views::MenuAnchorPosition::kTopLeft, source_type);
}

gfx::Rect SpacesBar::GetDropArea() const {
  // The tabs pass over the margins on their way to the bar, which is at the
  // foot of the tab strip.
  const gfx::Rect tab_strip = parent()->GetBoundsInScreen();
  const int top =
      GetBoundsInScreen().y() - GetProperty(views::kMarginsKey)->top();
  return gfx::Rect(tab_strip.x(), top, tab_strip.width(),
                   tab_strip.bottom() - top);
}

bool SpacesBar::HighlightAt(const std::optional<gfx::Point>& point_in_screen) {
  SpaceButton* target = nullptr;
  if (point_in_screen) {
    for (views::View* child : children()) {
      auto* const button = views::AsViewClass<SpaceButton>(child);
      if (!button->active() &&
          button->GetBoundsInScreen().Contains(*point_in_screen)) {
        target = button;
      }
    }
  }
  if (drop_button_ != target) {
    if (drop_button_) {
      drop_button_->SetHighlighted(false);
    }
    drop_button_ = target;
    if (target) {
      target->SetHighlighted(true);
    }
  }
  return target != nullptr;
}

base::OnceClosure SpacesBar::TakeTabs(std::vector<tabs::TabHandle> tabs) {
  if (drop_button_ == new_space_button_) {
    return base::BindOnce(&WindowSpaces::ShowNewSpaceEditor, spaces_,
                          std::move(tabs));
  }
  return base::BindOnce(&WindowSpaces::MoveTabsTo, spaces_,
                        drop_button_->space(), std::move(tabs));
}

void SpacesBar::OnSpacesChanged() {
  UpdateButtons();
  // The views of the tabs may not have followed the model yet.
  UpdateTabs();
  UpdateTabsSoon();
}

void SpacesBar::OnMenuClosed() {
  tab_strip_lock_.reset();
}

void SpacesBar::SetStacked(bool stacked) {
  if (stacked_ != stacked) {
    stacked_ = stacked;
    PreferredSizeChanged();
  }
}

void SpacesBar::UpdateButtons() {
  if (!spaces_) {
    return;
  }
  const SpacesService& service = spaces_->service();
  const std::vector<Space>& spaces = service.spaces();
  const size_t old_count = buttons_.size();
  if (buttons_.size() > spaces.size()) {
    HighlightAt(std::nullopt);
  }
  while (buttons_.size() > spaces.size()) {
    RemoveChildViewT(std::exchange(buttons_.back(), nullptr).get());
    buttons_.pop_back();
  }
  while (buttons_.size() < spaces.size()) {
    auto* const button =
        AddChildViewAt(std::make_unique<SpaceButton>(vector_icons::kHomeIcon),
                       buttons_.size());
    button->SetCallback(base::BindRepeating(
        [](SpacesBar* bar, SpaceButton* button) {
          if (bar->spaces_) {
            // The button may be reused for another space meanwhile.
            const std::string space = button->space();
            bar->spaces_->SwitchTo(space);
          }
        },
        base::Unretained(this), base::Unretained(button)));
    button->set_context_menu_controller(this);
    buttons_.push_back(button);
  }
  for (size_t i = 0; i < spaces.size(); ++i) {
    buttons_[i]->Update(spaces[i], service.GetDisplayName(i),
                        spaces[i].id == spaces_->active_space());
  }
  if (old_count != buttons_.size()) {
    PreferredSizeChanged();
  }
  InvalidateLayout();
}

void SpacesBar::UpdateTabs() {
  BrowserView* const browser_view =
      BrowserView::GetBrowserViewForBrowser(&browser_.get());
  TabStripRegionView* const tab_strip =
      browser_view ? browser_view->tab_strip_view() : nullptr;
  if (!tab_strip || !tab_strip->Contains(this)) {
    return;
  }

  // The tab strip's layout and its drags skip the children that something else
  // has hidden. A child can be a tab, a split or a group.
  std::map<views::View*, bool> children;
  const TabStripModel* const model = browser_->GetTabStripModel();
  for (tabs::TabInterface* tab : *model) {
    std::vector<views::View*> nested;
    views::View* view = tab_strip->GetTabAnchorView(tab->GetHandle());
    while (view &&
           !views::IsViewClass<UnpinnedTabContainerView>(view->parent()) &&
           !views::IsViewClass<PinnedTabContainerView>(view->parent())) {
      nested.push_back(view);
      view = view->parent();
    }
    if (!view) {
      continue;
    }
    children[view] |= !TabSpaces::IsTabHidden(tab);

    // A tab that was hidden on its own, before entering a split or a group, is
    // only hidden with it from then on. Collapsed groups hide their tabs too.
    const bool is_collapsed =
        tab->GetGroup() && model->IsGroupCollapsed(*tab->GetGroup());
    for (views::View* inner : nested) {
      if (!is_collapsed || views::IsViewClass<SplitTabView>(inner->parent())) {
        inner->SetVisible(true);
      }
    }
  }
  for (const auto& [child, visible] : children) {
    child->SetVisible(visible);
  }
}

void SpacesBar::UpdateTabsSoon() {
  weak_factory_.InvalidateWeakPtrs();
  base::SequencedTaskRunner::GetCurrentDefault()->PostTask(
      FROM_HERE,
      base::BindOnce(&SpacesBar::UpdateTabs, weak_factory_.GetWeakPtr()));
}

int SpacesBar::GetColumns(int width) const {
  const int count = buttons_.size() + 1;
  const int columns = (width + kGap) / (GetButtonSize() + kGap);
  return stacked_ ? 1 : std::clamp(columns, 1, count);
}

BEGIN_METADATA(SpacesBar)
END_METADATA

}  // namespace punku
