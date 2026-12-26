// Copyright 2026 The Punku Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/punku/spaces/window_spaces.h"

#include <algorithm>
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
#include "chrome/browser/ui/punku/spaces/space_editor.h"
#include "chrome/browser/ui/punku/spaces/space_icons.h"
#include "chrome/browser/ui/punku/spaces/spaces_service.h"
#include "chrome/browser/ui/tabs/tab_strip_model.h"
#include "chrome/browser/ui/tabs/tab_strip_model_delegate.h"
#include "chrome/common/webui_url_constants.h"
#include "components/sessions/content/session_tab_helper.h"
#include "components/sessions/core/session_id.h"
#include "components/tabs/public/split_tab_data.h"
#include "content/public/browser/web_contents.h"
#include "ui/menus/simple_menu_model.h"
#include "url/gurl.h"

namespace punku {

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
    // Even if it's already active, like a pinned tab, this deselects the tabs
    // that are now hidden.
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

  std::set<tabs::TabHandle> moving;
  for (const tabs::TabHandle handle : tabs) {
    tabs::TabInterface* const tab = handle.Get();
    if (!tab || tab->IsPinned() || !spaces_.contains(handle)) {
      continue;
    }
    if (tab->GetSplit()) {
      for (tabs::TabInterface* other :
           model()->GetSplitData(*tab->GetSplit())->ListTabs()) {
        moving.insert(other->GetHandle());
      }
    } else {
      moving.insert(handle);
    }
  }
  std::erase_if(moving, [&](tabs::TabHandle tab) {
    return GetSpace(tab.Get()) == space;
  });
  if (moving.empty()) {
    return;
  }

  // A group is in a single space, so it only goes along as a whole.
  std::set<tab_groups::TabGroupId> staying_groups;
  for (tabs::TabInterface* tab : *model()) {
    if (tab->GetGroup() && !moving.contains(tab->GetHandle())) {
      staying_groups.insert(*tab->GetGroup());
    }
  }
  std::vector<int> leaving_group;
  std::vector<tabs::TabHandle> moving_in_order;
  for (tabs::TabInterface* tab : *model()) {
    if (moving.contains(tab->GetHandle())) {
      moving_in_order.push_back(tab->GetHandle());
      if (tab->GetGroup() && staying_groups.contains(*tab->GetGroup())) {
        leaving_group.push_back(model()->GetIndexOfTab(tab));
      }
    }
  }
  if (!leaving_group.empty()) {
    model()->RemoveFromGroup(leaving_group);
  }

  for (const tabs::TabHandle handle : moving_in_order) {
    tabs::TabInterface* const tab = handle.Get();
    SetSpace(tab, space);
    if (!tab->GetGroup() && !tab->GetSplit()) {
      model()->MoveWebContentsAt(model()->GetIndexOfTab(tab),
                                 model()->count() - 1,
                                 /*select_after_move=*/false, std::nullopt);
    }
  }

  tabs::TabInterface* const active = model()->GetActiveTab();
  if (active && moving.contains(active->GetHandle())) {
    active_space_ = space;
    last_active_tabs_[space] = active->GetHandle();
  }
  for (const tabs::TabHandle handle : moving_in_order) {
    if (IsHidden(handle.Get())) {
      model()->DeselectTabAt(model()->GetIndexOfTab(handle.Get()));
    }
  }
  NotifyChanged();
}

void WindowSpaces::ShowNewSpaceEditor(std::vector<tabs::TabHandle> tabs) {
  std::vector<std::string> used_icons;
  for (const Space& space : service_->spaces()) {
    used_icons.push_back(space.icon);
  }
  punku::ShowSpaceEditor(
      &browser_.get(), /*is_new=*/true, std::u16string(),
      GetUnusedSpaceIcon(used_icons),
      base::BindOnce(
          [](base::WeakPtr<WindowSpaces> window,
             const std::vector<tabs::TabHandle>& tabs,
             const std::u16string& name, const std::string& icon) {
            if (window) {
              const std::string space = window->service().Add(name, icon);
              window->MoveTabsTo(space, tabs);
              window->SwitchTo(space);
            }
          },
          GetWeakPtr(), std::move(tabs)));
}

void WindowSpaces::ShowSpaceEditor(const std::string& space) {
  const std::optional<size_t> index = service_->GetIndex(space);
  if (!index) {
    return;
  }
  punku::ShowSpaceEditor(
      &browser_.get(), /*is_new=*/false, service_->GetDisplayName(*index),
      service_->spaces()[*index].icon,
      base::BindOnce(
          [](base::WeakPtr<WindowSpaces> window, const std::string& space,
             const std::u16string& old_name, const std::u16string& name,
             const std::string& icon) {
            if (!window) {
              return;
            }
            // A name that nobody gave it follows its position, so accepting
            // the one that's shown doesn't set it.
            const std::optional<size_t> index =
                window->service().GetIndex(space);
            const bool keep_unnamed =
                index && window->service().spaces()[*index].name.empty() &&
                name == old_name;
            window->service().Edit(
                space, keep_unnamed ? std::u16string() : name, icon);
          },
          GetWeakPtr(), space, service_->GetDisplayName(*index)));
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
  return !tab->IsPinned() && GetSpace(tab) != active_space_;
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
  const bool can_move =
      std::ranges::any_of(tabs, [this](tabs::TabHandle handle) {
        const tabs::TabInterface* const tab = handle.Get();
        return tab && !tab->IsPinned() && spaces_.contains(handle);
      });
  return can_move
             ? std::make_unique<MoveToSpaceMenu>(&browser_.get(), this, tabs)
             : nullptr;
}

std::string WindowSpaces::GetKnownSpace(const tabs::TabInterface* tab) const {
  const std::string* const space = base::FindOrNull(spaces_, tab->GetHandle());
  return space ? *space : std::string();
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
      const std::string restored =
          TabSpaces::TakeRestoredSpace(inserted.contents);
      const bool is_restored = service_->GetIndex(restored).has_value();
      SetSpace(inserted.tab, is_restored
                                 ? restored
                                 : ChooseSpace(inserted.tab, inserted.index));
      restored_active_tab |= is_restored && inserted.tab == selection.new_tab;
    }
  } else if (change.type() == TabStripModelChange::kRemoved) {
    for (const auto& removed : change.GetRemove()->contents) {
      spaces_.erase(removed.tab->GetHandle());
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
  if (!tab->IsPinned()) {
    SetSpace(tab, active_space_);
  }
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
    const std::string space =
        GetSpace(std::ranges::contains(tabs, active) ? active : tabs.front());
    for (tabs::TabInterface* tab : tabs) {
      SetSpace(tab, space);
    }
  }
  NotifyChanged();
}

std::string WindowSpaces::ChooseSpace(tabs::TabInterface* tab, int index) {
  if (new_tab_space_) {
    return *new_tab_space_;
  }
  const tabs::TabInterface* const opener = model()->GetOpenerOfTabAt(index);
  return opener && !opener->IsPinned() ? GetSpace(opener) : active_space_;
}

void WindowSpaces::FollowActiveTab(tabs::TabInterface* tab, bool is_restored) {
  // A pinned tab is in every space, so it only decides which one to show when
  // it's the active tab of a restored session.
  if (!tab->IsPinned() || is_restored ||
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

bool WindowSpaces::HasTabs(const std::string& space) const {
  return std::ranges::any_of(*model(), [&](tabs::TabInterface* tab) {
    return !tab->IsPinned() && GetSpace(tab) == space;
  });
}

tabs::TabInterface* WindowSpaces::FindTabToShow(
    const std::string& space) const {
  if (const auto it = last_active_tabs_.find(space);
      it != last_active_tabs_.end() && spaces_.contains(it->second)) {
    tabs::TabInterface* const tab = it->second.Get();
    if (tab->IsPinned() || GetSpace(tab) == space) {
      return tab;
    }
  }

  tabs::TabInterface* latest = nullptr;
  for (tabs::TabInterface* tab : *model()) {
    if (!tab->IsPinned() && GetSpace(tab) == space &&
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

void WindowSpaces::SetSpace(tabs::TabInterface* tab, const std::string& space) {
  std::string& current = spaces_[tab->GetHandle()];
  if (current == space) {
    return;
  }
  current = space;

  content::WebContents* const contents = tab->GetContents();
  SessionService* const session =
      SessionServiceFactory::GetForProfile(browser_->GetProfile());
  const SessionID tab_id = sessions::SessionTabHelper::IdForTab(contents);
  if (session && tab_id.is_valid()) {
    session->AddTabExtraData(browser_->GetSessionID(), tab_id, kSessionKey,
                             space);
  }
}

TabStripModel* WindowSpaces::model() const {
  return browser_->GetTabStripModel();
}

}  // namespace punku
