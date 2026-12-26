// Copyright 2026 The Punku Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_PUNKU_SPACES_WINDOW_SPACES_H_
#define CHROME_BROWSER_UI_PUNKU_SPACES_WINDOW_SPACES_H_

#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "base/callback_list.h"
#include "base/memory/raw_ref.h"
#include "base/memory/weak_ptr.h"
#include "base/time/time.h"
#include "chrome/browser/ui/punku/spaces/tab_spaces.h"
#include "chrome/browser/ui/tabs/tab_strip_model_observer.h"
#include "components/tabs/public/tab_interface.h"
#include "ui/base/unowned_user_data/scoped_unowned_user_data.h"

class BrowserWindowInterface;
class TabStripModel;

namespace punku {

class SpacesService;

// The spaces of a window: which one each of its tabs is in, and which one it
// shows. They're all in the same tab strip model, and what isn't shown is only
// hidden. Pinned tabs are shown in every space, unless they're only pinned in
// theirs. The active tab is always shown, so activating a hidden one also shows
// its space.
class WindowSpaces : public TabSpaces, public TabStripModelObserver {
 public:
  WindowSpaces(SpacesService* service, BrowserWindowInterface* browser);
  WindowSpaces(const WindowSpaces&) = delete;
  WindowSpaces& operator=(const WindowSpaces&) = delete;
  ~WindowSpaces() override;

  SpacesService& service() const { return *service_; }
  const std::string& active_space() const { return active_space_; }

  // Shows `space` with the tab last used in it, or a new one if it's empty.
  void SwitchTo(const std::string& space);

  // TabSpaces:
  // Moves `tabs` to `space`, with the rest of their splits. The ones that are
  // pinned stay so, but only there. The window follows the active tab.
  void MoveTabsTo(const std::string& space,
                  const std::vector<tabs::TabHandle>& tabs) override;

  // Pins again the ones of `tabs` that a drag has unpinned.
  void RestorePins(const std::vector<tabs::TabHandle>& tabs);

  // Asks for what a new space is like, and then shows it. It gets `tabs`, or a
  // new tab if there are none.
  void ShowNewSpaceEditor(std::vector<tabs::TabHandle> tabs = {});
  void ShowSpaceEditor(const std::string& space);

  // Puts the tabs of `space`, which no longer exists, in `heir`.
  void ReplaceSpace(const std::string& space, const std::string& heir);

  // Puts the pins that all windows share in the spaces that the service says.
  void SyncPins();

  // Runs `callback` when the spaces, the one that's shown or its tabs may have
  // changed.
  base::CallbackListSubscription RegisterChanged(
      base::RepeatingClosure callback);
  void NotifyChanged();

  base::WeakPtr<WindowSpaces> GetWeakPtr();

 private:
  // TabSpaces:
  bool IsHidden(const tabs::TabInterface* tab) const override;
  void Run(int command_id) override;
  std::unique_ptr<ui::SimpleMenuModel> CreateMenuToMove(
      const std::vector<tabs::TabHandle>& tabs) override;
  std::optional<int> GetPinLabel(
      const std::vector<tabs::TabHandle>& tabs) const override;
  bool TogglePins(const std::vector<tabs::TabHandle>& tabs) override;
  std::optional<content::StoragePartitionConfig> GetPartition() const override;
  SessionData GetData(const tabs::TabInterface* tab) const override;

  // TabStripModelObserver:
  void OnTabStripModelChanged(
      TabStripModel* tab_strip_model,
      const TabStripModelChange& change,
      const TabStripSelectionChange& selection) override;
  void OnTabPinnedStateChanged(tabs::TabInterface* tab, int index) override;
  void TabGroupedStateChanged(TabStripModel* tab_strip_model,
                              std::optional<tab_groups::TabGroupId> old_group,
                              std::optional<tab_groups::TabGroupId> new_group,
                              tabs::TabInterface* tab,
                              int index) override;
  void OnSplitTabChanged(const SplitTabChange& change) override;

  // Decides the space of a tab that has just been inserted.
  std::string ChooseSpace(tabs::TabInterface* tab, int index);

  // Shows the space of the tab that has just been activated.
  void FollowActiveTab(tabs::TabInterface* tab, bool is_restored);

  // Switches back after closing the last tab of a space.
  void ReturnTo(const std::string& space);

  // Returns whether `tab` can be shown for `space` when it's the turn of any of
  // its tabs. The pins that aren't loaded can't.
  bool IsCandidate(const tabs::TabInterface* tab,
                   const std::string& space) const;
  bool HasTabs(const std::string& space) const;
  tabs::TabInterface* FindTabToShow(const std::string& space) const;

  std::string GetSpace(const tabs::TabInterface* tab) const;
  bool IsPinnedInSpace(const tabs::TabInterface* tab) const;
  bool IsInEverySpace(const tabs::TabInterface* tab) const;

  // These also tell the session.
  void SetSpace(tabs::TabInterface* tab, const std::string& space);
  void SetPinnedInSpace(tabs::TabInterface* tab, bool pinned_in_space);
  void SaveSessionData(tabs::TabInterface* tab,
                       const char* key,
                       const std::string& value);

  // Tells the service where the pins among `tabs` are, for the other windows.
  void SharePins(const std::vector<tabs::TabInterface*>& tabs);
  void SyncPinsSoon(base::TimeDelta delay = base::TimeDelta());

  // Returns `tabs` with the rest of their splits, in the order of the model.
  std::vector<tabs::TabInterface*> WithSplits(
      const std::vector<tabs::TabHandle>& tabs) const;

  TabStripModel* model() const;

  const raw_ref<SpacesService> service_;
  const raw_ref<BrowserWindowInterface> browser_;

  std::string active_space_;
  // For a tab that's pinned in every space, it's the one where it was last
  // active, to show the same one when the session is restored with it active.
  std::map<tabs::TabHandle, std::string> spaces_;
  // The pinned tabs that are only in their space.
  std::set<tabs::TabHandle> pinned_in_space_;
  // The tabs that will be, once they're pinned.
  std::set<tabs::TabHandle> pinning_in_space_;
  std::map<std::string, tabs::TabHandle> last_active_tabs_;

  // The space for the new tab that's being opened, if it isn't up to
  // ChooseSpace().
  std::optional<std::string> new_tab_space_;

  bool is_sync_scheduled_ = false;

  base::RepeatingClosureList changed_callbacks_;
  ui::ScopedUnownedUserData<TabSpaces> scoped_unowned_user_data_;
  base::WeakPtrFactory<WindowSpaces> weak_factory_{this};
};

}  // namespace punku

#endif  // CHROME_BROWSER_UI_PUNKU_SPACES_WINDOW_SPACES_H_
