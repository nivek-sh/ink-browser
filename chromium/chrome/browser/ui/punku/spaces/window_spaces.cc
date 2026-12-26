// Copyright 2026 The Punku Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/punku/spaces/window_spaces.h"

#include <algorithm>
#include <iterator>
#include <set>
#include <utility>

#include "base/auto_reset.h"
#include "base/containers/map_util.h"
#include "base/functional/bind.h"
#include "base/task/sequenced_task_runner.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/sessions/session_restore.h"
#include "chrome/browser/sessions/session_service.h"
#include "chrome/browser/sessions/session_service_factory.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/punku/spaces/move_to_space_menu.h"
#include "chrome/browser/ui/punku/spaces/space_commands.h"
#include "chrome/browser/ui/punku/spaces/space_container.h"
#include "chrome/browser/ui/punku/spaces/space_editor.h"
#include "chrome/browser/ui/punku/spaces/space_icons.h"
#include "chrome/browser/ui/punku/spaces/spaces_service.h"
#include "chrome/browser/ui/tabs/helium_pins_tab_controller.h"
#include "chrome/browser/ui/tabs/helium_pins_util.h"
#include "chrome/browser/ui/tabs/tab_strip_model.h"
#include "chrome/browser/ui/tabs/tab_strip_model_delegate.h"
#include "chrome/common/webui_url_constants.h"
#include "chrome/grit/generated_resources.h"
#include "components/sessions/content/session_tab_helper.h"
#include "components/sessions/core/session_id.h"
#include "components/tabs/public/split_tab_data.h"
#include "content/public/browser/storage_partition_config.h"
#include "content/public/browser/web_contents.h"
#include "ui/menus/simple_menu_model.h"
#include "url/gurl.h"

namespace punku {

namespace {

// How long to wait for a drag, which pins and unpins the tabs as it goes.
constexpr base::TimeDelta kSyncRetryDelay = base::Milliseconds(250);

// What the session has for true, which only matters because it isn't empty.
constexpr char kYes[] = "1";

}  // namespace

WindowSpaces::WindowSpaces(SpacesService* service,
                           BrowserWindowInterface* browser)
    : service_(*service),
      browser_(*browser),
      active_space_(service->GetInitialSpace()),
      scoped_unowned_user_data_(browser->GetUnownedUserDataHost(), *this) {
  for (tabs::TabInterface* tab : *model()) {
    spaces_[tab->GetHandle()] = active_space_;
  }
  model()->AddObserver(this);
}

WindowSpaces::~WindowSpaces() = default;

void WindowSpaces::SwitchTo(const std::string& space) {
  if (space == active_space_ || !service_->GetIndex(space)) {
    return;
  }
  active_space_ = space;
  if (tabs::TabInterface* const tab = FindTabToShow(space)) {
    // Even if it's already active, like a tab that's pinned in every space,
    // this deselects the tabs that are now hidden.
    model()->ActivateTab(tab);
    SetSpace(tab, space);
  } else {
    base::AutoReset<std::optional<std::string>> new_tab_space(&new_tab_space_,
                                                              space);
    model()->delegate()->AddTabAt(GURL(), -1, /*foreground=*/true);
  }
  NotifyChanged();
}

void WindowSpaces::MoveTabsTo(const std::string& space,
                              const std::vector<tabs::TabHandle>& tabs) {
  if (!service_->GetIndex(space)) {
    return;
  }

  std::vector<tabs::TabInterface*> moving = WithSplits(tabs);
  std::erase_if(moving, [&](tabs::TabInterface* tab) {
    return !IsInEverySpace(tab) && GetSpace(tab) == space;
  });
  if (moving.empty()) {
    return;
  }

  // A group is in a single space, so it only goes along as a whole.
  std::set<tab_groups::TabGroupId> staying_groups;
  for (tabs::TabInterface* tab : *model()) {
    if (tab->GetGroup() && !std::ranges::contains(moving, tab)) {
      staying_groups.insert(*tab->GetGroup());
    }
  }
  std::vector<int> leaving_group;
  for (tabs::TabInterface* tab : moving) {
    if (tab->GetGroup() && staying_groups.contains(*tab->GetGroup())) {
      leaving_group.push_back(model()->GetIndexOfTab(tab));
    }
  }
  if (!leaving_group.empty()) {
    model()->RemoveFromGroup(leaving_group);
  }

  for (tabs::TabInterface* tab : moving) {
    SetPinnedInSpace(tab, tab->IsPinned());
    SetSpace(tab, space);
    if (!tab->IsPinned() && !tab->GetGroup() && !tab->GetSplit()) {
      model()->MoveWebContentsAt(model()->GetIndexOfTab(tab),
                                 model()->count() - 1,
                                 /*select_after_move=*/false, std::nullopt);
    }
  }

  tabs::TabInterface* const active = model()->GetActiveTab();
  if (active && std::ranges::contains(moving, active)) {
    active_space_ = space;
    last_active_tabs_[space] = active->GetHandle();
  }
  for (tabs::TabInterface* tab : moving) {
    if (IsHidden(tab)) {
      model()->DeselectTabAt(model()->GetIndexOfTab(tab));
    }
  }
  SharePins(moving);
  NotifyChanged();
}

void WindowSpaces::RestorePins(const std::vector<tabs::TabHandle>& tabs) {
  std::vector<int> unpinned;
  for (tabs::TabInterface* tab : WithSplits(tabs)) {
    if (!tab->IsPinned()) {
      unpinned.push_back(model()->GetIndexOfTab(tab));
      if (IsPinnedInSpace(tab)) {
        pinning_in_space_.insert(tab->GetHandle());
      }
    }
  }
  model()->SetTabsPinned(unpinned, true);
}

void WindowSpaces::ShowNewSpaceEditor(std::vector<tabs::TabHandle> tabs) {
  std::vector<std::string> used_icons;
  for (const Space& space : service_->spaces()) {
    used_icons.push_back(space.icon);
  }
  punku::ShowSpaceEditor(
      &browser_.get(), {.icon = GetUnusedSpaceIcon(used_icons)},
      base::BindOnce(
          [](base::WeakPtr<WindowSpaces> window,
             const std::vector<tabs::TabHandle>& tabs, const Space& space) {
            if (window) {
              const std::string id = window->service().Add(space);
              window->MoveTabsTo(id, tabs);
              window->SwitchTo(id);
            }
          },
          GetWeakPtr(), std::move(tabs)));
}

void WindowSpaces::ShowSpaceEditor(const std::string& space) {
  const std::optional<size_t> index = service_->GetIndex(space);
  if (!index) {
    return;
  }
  Space edited = service_->spaces()[*index];
  // A name that nobody gave it follows its position, so accepting the one
  // that's shown doesn't set it.
  const std::u16string shown_name =
      edited.name.empty() ? service_->GetDisplayName(*index) : std::u16string();
  if (edited.name.empty()) {
    edited.name = shown_name;
  }
  punku::ShowSpaceEditor(
      &browser_.get(), edited,
      base::BindOnce(
          [](base::WeakPtr<WindowSpaces> window,
             const std::u16string& shown_name, const Space& space) {
            if (window) {
              Space edited = space;
              if (edited.name == shown_name) {
                edited.name.clear();
              }
              window->service().Edit(edited);
            }
          },
          GetWeakPtr(), shown_name));
}

void WindowSpaces::ReplaceSpace(const std::string& space,
                                const std::string& heir) {
  for (tabs::TabInterface* tab : *model()) {
    if (GetSpace(tab) == space) {
      SetSpace(tab, heir);
    }
  }
  last_active_tabs_.erase(space);
  if (active_space_ == space) {
    active_space_ = heir;
    if (tabs::TabInterface* const active = model()->GetActiveTab()) {
      last_active_tabs_[heir] = active->GetHandle();
    }
  }
}

void WindowSpaces::SyncPins() {
  if (model()->empty() || model()->closing_all()) {
    return;
  }
  if (!model()->delegate()->IsTabStripEditable()) {
    SyncPinsSoon(kSyncRetryDelay);
    return;
  }

  // What a tab was as a pin doesn't matter once it's unpinned.
  std::erase_if(pinned_in_space_, [](tabs::TabHandle handle) {
    const tabs::TabInterface* const tab = handle.Get();
    return !tab || !tab->IsPinned();
  });

  const auto get_pin_space = [this](tabs::TabInterface* tab) {
    const auto* const pin = helium_pins::HeliumPinsTabController::From(tab);
    return pin && pin->IsLinkedPin() ? service_->GetPinSpace(pin->pin_id())
                                     : std::nullopt;
  };
  std::vector<tabs::TabInterface*> to_share;
  bool changed = false;
  for (tabs::TabInterface* tab : *model()) {
    if (!tab->IsPinned()) {
      continue;
    }
    // A split is in a single space, and the first of its tabs decides.
    tabs::TabInterface* const leader =
        tab->GetSplit()
            ? model()->GetSplitData(*tab->GetSplit())->ListTabs().front()
            : tab;
    const std::optional<std::string> space = get_pin_space(leader);
    if (!space) {
      if (IsPinnedInSpace(tab)) {
        to_share.push_back(tab);
      }
      continue;
    }
    if (get_pin_space(tab) != space) {
      to_share.push_back(tab);
    }
    const bool in_space = service_->GetIndex(*space).has_value();
    if (IsPinnedInSpace(tab) != in_space ||
        (in_space && GetSpace(tab) != *space)) {
      SetPinnedInSpace(tab, in_space);
      if (in_space) {
        SetSpace(tab, *space);
      }
      changed = true;
    }
  }
  SharePins(to_share);

  if (changed) {
    tabs::TabInterface* const active = model()->GetActiveTab();
    if (active && IsHidden(active)) {
      FollowActiveTab(active, /*is_restored=*/false);
    }
    NotifyChanged();
  }
}

base::CallbackListSubscription WindowSpaces::RegisterChanged(
    base::RepeatingClosure callback) {
  return changed_callbacks_.Add(std::move(callback));
}

void WindowSpaces::NotifyChanged() {
  changed_callbacks_.Notify();
}

base::WeakPtr<WindowSpaces> WindowSpaces::GetWeakPtr() {
  return weak_factory_.GetWeakPtr();
}

bool WindowSpaces::IsHidden(const tabs::TabInterface* tab) const {
  return !IsInEverySpace(tab) && GetSpace(tab) != active_space_;
}

void WindowSpaces::Run(int command_id) {
  const std::vector<Space>& spaces = service_->spaces();
  const int count = static_cast<int>(spaces.size());
  const int active = service_->GetIndex(active_space_).value_or(0);

  if (command_id == kNextSpaceCommand) {
    SwitchTo(spaces[(active + 1) % count].id);
  } else if (command_id == kPreviousSpaceCommand) {
    SwitchTo(spaces[(active + count - 1) % count].id);
  } else if (command_id == kNewSpaceCommand) {
    ShowNewSpaceEditor();
  } else if (const int to_switch = command_id - kSwitchToSpaceCommand;
             to_switch >= 0 && to_switch < kNumberedSpaces) {
    if (to_switch < count) {
      SwitchTo(spaces[to_switch].id);
    }
  } else if (const int to_move = command_id - kMoveTabToSpaceCommand;
             to_move >= 0 && to_move < kNumberedSpaces && to_move < count) {
    std::vector<tabs::TabHandle> selected;
    for (tabs::TabInterface* tab : *model()) {
      if (tab->IsSelected()) {
        selected.push_back(tab->GetHandle());
      }
    }
    MoveTabsTo(spaces[to_move].id, selected);
  }
}

std::unique_ptr<ui::SimpleMenuModel> WindowSpaces::CreateMenuToMove(
    const std::vector<tabs::TabHandle>& tabs) {
  return std::make_unique<MoveToSpaceMenu>(&browser_.get(), this, tabs);
}

std::optional<int> WindowSpaces::GetPinLabel(
    const std::vector<tabs::TabHandle>& tabs) const {
  if (service_->spaces().size() == 1) {
    return std::nullopt;
  }
  return std::ranges::all_of(
             WithSplits(tabs),
             [this](tabs::TabInterface* tab) { return IsPinnedInSpace(tab); })
             ? IDS_PUNKU_SPACES_PIN_IN_ALL
             : IDS_PUNKU_SPACES_PIN_IN_ONE;
}

bool WindowSpaces::TogglePins(const std::vector<tabs::TabHandle>& tabs) {
  const std::vector<tabs::TabInterface*> all = WithSplits(tabs);
  const bool pin_in_space = !std::ranges::all_of(
      all, [this](tabs::TabInterface* tab) { return IsPinnedInSpace(tab); });
  pinning_in_space_.clear();
  for (tabs::TabInterface* tab : all) {
    if (!tab->IsPinned()) {
      pinning_in_space_.insert(tab->GetHandle());
      continue;
    }
    if (IsInEverySpace(tab)) {
      SetSpace(tab, active_space_);
    }
    SetPinnedInSpace(tab, pin_in_space);
  }
  SharePins(all);
  NotifyChanged();
  return !pinning_in_space_.empty();
}

std::optional<content::StoragePartitionConfig> WindowSpaces::GetPartition()
    const {
  const std::optional<size_t> index = service_->GetIndex(active_space_);
  return index ? GetSpacePartition(browser_->GetProfile(),
                                   service_->spaces()[*index])
               : std::nullopt;
}

TabSpaces::SessionData WindowSpaces::GetData(
    const tabs::TabInterface* tab) const {
  SessionData data;
  if (const std::string* const space =
          base::FindOrNull(spaces_, tab->GetHandle())) {
    data[kSpaceKey] = *space;
    if (IsPinnedInSpace(tab)) {
      data[kPinnedInSpaceKey] = kYes;
    }
  }
  return data;
}

void WindowSpaces::OnTabStripModelChanged(
    TabStripModel* tab_strip_model,
    const TabStripModelChange& change,
    const TabStripSelectionChange& selection) {
  const std::string old_space = active_space_;
  bool restored_active_tab = false;
  bool closed_page = false;

  if (change.type() == TabStripModelChange::kInserted) {
    for (const auto& inserted : change.GetInsert()->contents) {
      const SessionData data = TabSpaces::TakeSessionData(inserted.contents);
      const std::string* const restored =
          base::FindOrNull(data, std::string(kSpaceKey));
      const bool is_restored =
          restored && service_->GetIndex(*restored).has_value();
      SetSpace(inserted.tab, is_restored
                                 ? *restored
                                 : ChooseSpace(inserted.tab, inserted.index));
      const std::string* const pinned =
          base::FindOrNull(data, std::string(kPinnedInSpaceKey));
      SetPinnedInSpace(inserted.tab, is_restored && inserted.tab->IsPinned() &&
                                         pinned && !pinned->empty());
      if (inserted.tab->IsPinned()) {
        // It doesn't have its pin yet if it's a copy for this window.
        SyncPinsSoon();
      }
      restored_active_tab |= is_restored && inserted.tab == selection.new_tab;
    }
  } else if (change.type() == TabStripModelChange::kRemoved) {
    for (const auto& removed : change.GetRemove()->contents) {
      spaces_.erase(removed.tab->GetHandle());
      pinned_in_space_.erase(removed.tab->GetHandle());
      pinning_in_space_.erase(removed.tab->GetHandle());
      closed_page |=
          TabRemoveReasonUtils::WillDeleteTab(removed.remove_reason) &&
          removed.contents->GetVisibleURL() != chrome::kChromeUINewTabURL;
    }
  }

  // The tabs of a window that's closing keep the space they had.
  if (tab_strip_model->closing_all()) {
    return;
  }

  if (selection.active_tab_changed() && selection.new_tab) {
    std::map<std::string, tabs::TabHandle> last_active_tabs = last_active_tabs_;
    FollowActiveTab(selection.new_tab, restored_active_tab);

    // Closing the last page of a space leaves a new tab in it, instead of
    // showing another space. Closing that new tab does leave the space. The
    // model can't change until it has told everyone about this, so a tab of the
    // other space is active until then, which doesn't count as using it.
    if (change.type() == TabStripModelChange::kRemoved &&
        active_space_ != old_space && (closed_page || HasTabs(old_space))) {
      last_active_tabs_ = std::move(last_active_tabs);
      base::SequencedTaskRunner::GetCurrentDefault()->PostTask(
          FROM_HERE,
          base::BindOnce(&WindowSpaces::ReturnTo, GetWeakPtr(), old_space));
    }
  }
  NotifyChanged();
}

void WindowSpaces::OnTabPinnedStateChanged(tabs::TabInterface* tab, int index) {
  if (tab->IsPinned()) {
    SetPinnedInSpace(tab, pinning_in_space_.erase(tab->GetHandle()) > 0);
  } else if (!IsPinnedInSpace(tab)) {
    SetSpace(tab, active_space_);
  }
  // The pin isn't in the list of all windows yet, or is still there.
  SyncPinsSoon();
  NotifyChanged();
}

void WindowSpaces::TabGroupedStateChanged(
    TabStripModel* tab_strip_model,
    std::optional<tab_groups::TabGroupId> old_group,
    std::optional<tab_groups::TabGroupId> new_group,
    tabs::TabInterface* tab,
    int index) {
  if (new_group) {
    for (tabs::TabInterface* other : *model()) {
      if (other != tab && other->GetGroup() == new_group) {
        SetSpace(tab, GetSpace(other));
        break;
      }
    }
    if (tab == model()->GetActiveTab()) {
      FollowActiveTab(tab, /*is_restored=*/false);
    }
  }
  NotifyChanged();
}

void WindowSpaces::OnSplitTabChanged(const SplitTabChange& change) {
  if (change.type == SplitTabChange::Type::kAdded ||
      change.type == SplitTabChange::Type::kContentsChanged) {
    const std::vector<tabs::TabInterface*> tabs =
        model()->GetSplitData(change.split_id)->ListTabs();
    tabs::TabInterface* const active = model()->GetActiveTab();
    tabs::TabInterface* const leader =
        std::ranges::contains(tabs, active) ? active : tabs.front();
    const std::string space = GetSpace(leader);
    const bool pinned_in_space = IsPinnedInSpace(leader);
    for (tabs::TabInterface* tab : tabs) {
      SetSpace(tab, space);
      SetPinnedInSpace(tab, pinned_in_space);
    }
    if (leader->IsPinned()) {
      SyncPinsSoon();
    }
  }
  NotifyChanged();
}

std::string WindowSpaces::ChooseSpace(tabs::TabInterface* tab, int index) {
  if (new_tab_space_) {
    return *new_tab_space_;
  }
  const tabs::TabInterface* const opener = model()->GetOpenerOfTabAt(index);
  return opener && !IsInEverySpace(opener) ? GetSpace(opener) : active_space_;
}

void WindowSpaces::FollowActiveTab(tabs::TabInterface* tab, bool is_restored) {
  // A tab that's in every space only decides which one to show when it's the
  // active tab of a restored session.
  if (!IsInEverySpace(tab) || is_restored ||
      SessionRestore::IsRestoring(browser_->GetProfile())) {
    active_space_ = GetSpace(tab);
  }
  SetSpace(tab, active_space_);
  last_active_tabs_[active_space_] = tab->GetHandle();
}

void WindowSpaces::ReturnTo(const std::string& space) {
  if (!model()->empty() && !model()->closing_all()) {
    SwitchTo(space);
  }
}

bool WindowSpaces::IsCandidate(const tabs::TabInterface* tab,
                               const std::string& space) const {
  return !IsInEverySpace(tab) && GetSpace(tab) == space &&
         !(tab->IsPinned() && helium_pins::IsHibernated(tab->GetContents()));
}

bool WindowSpaces::HasTabs(const std::string& space) const {
  return std::ranges::any_of(*model(), [&](tabs::TabInterface* tab) {
    return IsCandidate(tab, space);
  });
}

tabs::TabInterface* WindowSpaces::FindTabToShow(
    const std::string& space) const {
  if (const auto it = last_active_tabs_.find(space);
      it != last_active_tabs_.end() && spaces_.contains(it->second)) {
    tabs::TabInterface* const tab = it->second.Get();
    if (IsInEverySpace(tab) || GetSpace(tab) == space) {
      return tab;
    }
  }

  tabs::TabInterface* latest = nullptr;
  for (tabs::TabInterface* tab : *model()) {
    if (IsCandidate(tab, space) &&
        (!latest || tab->GetContents()->GetLastActiveTime() >
                        latest->GetContents()->GetLastActiveTime())) {
      latest = tab;
    }
  }
  return latest;
}

std::string WindowSpaces::GetSpace(const tabs::TabInterface* tab) const {
  const std::string* const space = base::FindOrNull(spaces_, tab->GetHandle());
  return space ? *space : active_space_;
}

bool WindowSpaces::IsPinnedInSpace(const tabs::TabInterface* tab) const {
  return pinned_in_space_.contains(tab->GetHandle());
}

bool WindowSpaces::IsInEverySpace(const tabs::TabInterface* tab) const {
  return tab->IsPinned() && !IsPinnedInSpace(tab);
}

void WindowSpaces::SetSpace(tabs::TabInterface* tab, const std::string& space) {
  std::string& current = spaces_[tab->GetHandle()];
  if (current != space) {
    current = space;
    SaveSessionData(tab, kSpaceKey, space);
  }
}

void WindowSpaces::SetPinnedInSpace(tabs::TabInterface* tab,
                                    bool pinned_in_space) {
  if (IsPinnedInSpace(tab) == pinned_in_space) {
    return;
  }
  if (pinned_in_space) {
    pinned_in_space_.insert(tab->GetHandle());
  } else {
    pinned_in_space_.erase(tab->GetHandle());
  }
  SaveSessionData(tab, kPinnedInSpaceKey, pinned_in_space ? kYes : "");
}

void WindowSpaces::SaveSessionData(tabs::TabInterface* tab,
                                   const char* key,
                                   const std::string& value) {
  SessionService* const session =
      SessionServiceFactory::GetForProfile(browser_->GetProfile());
  const SessionID tab_id =
      sessions::SessionTabHelper::IdForTab(tab->GetContents());
  if (session && tab_id.is_valid()) {
    session->AddTabExtraData(browser_->GetSessionID(), tab_id, key, value);
  }
}

void WindowSpaces::SharePins(const std::vector<tabs::TabInterface*>& tabs) {
  std::map<std::string, std::string> spaces;
  for (tabs::TabInterface* tab : tabs) {
    const auto* const pin = helium_pins::HeliumPinsTabController::From(tab);
    if (pin && pin->IsLinkedPin()) {
      spaces[pin->pin_id()] =
          IsPinnedInSpace(tab) ? GetSpace(tab) : std::string();
    }
  }
  service_->SetPinSpaces(spaces);
}

void WindowSpaces::SyncPinsSoon(base::TimeDelta delay) {
  if (is_sync_scheduled_) {
    return;
  }
  is_sync_scheduled_ = true;
  base::SequencedTaskRunner::GetCurrentDefault()->PostDelayedTask(
      FROM_HERE,
      base::BindOnce(
          [](base::WeakPtr<WindowSpaces> window) {
            if (window) {
              window->is_sync_scheduled_ = false;
              window->SyncPins();
            }
          },
          GetWeakPtr()),
      delay);
}

std::vector<tabs::TabInterface*> WindowSpaces::WithSplits(
    const std::vector<tabs::TabHandle>& tabs) const {
  std::set<tabs::TabInterface*> all;
  for (const tabs::TabHandle handle : tabs) {
    tabs::TabInterface* const tab = handle.Get();
    if (!tab || !spaces_.contains(handle)) {
      continue;
    }
    all.insert(tab);
    if (tab->GetSplit()) {
      const std::vector<tabs::TabInterface*> split =
          model()->GetSplitData(*tab->GetSplit())->ListTabs();
      all.insert(split.begin(), split.end());
    }
  }
  std::vector<tabs::TabInterface*> in_order;
  std::ranges::copy_if(
      *model(), std::back_inserter(in_order),
      [&all](tabs::TabInterface* tab) { return all.contains(tab); });
  return in_order;
}

TabStripModel* WindowSpaces::model() const {
  return browser_->GetTabStripModel();
}

}  // namespace punku
