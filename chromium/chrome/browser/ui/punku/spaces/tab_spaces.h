// Copyright 2026 The Punku Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_PUNKU_SPACES_TAB_SPACES_H_
#define CHROME_BROWSER_UI_PUNKU_SPACES_TAB_SPACES_H_

#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "components/tab_groups/tab_group_id.h"
#include "components/tabs/public/tab_interface.h"
#include "ui/base/unowned_user_data/scoped_unowned_user_data.h"

class BrowserWindowInterface;
class TabStripModel;

namespace content {
class StoragePartitionConfig;
class WebContents;
}  // namespace content

namespace ui {
class SimpleMenuModel;
}  // namespace ui

namespace punku {

// What Chromium's code needs from the spaces of a window. Windows without
// spaces, like incognito ones, popups and apps, don't have it.
class TabSpaces {
 public:
  DECLARE_USER_DATA(TabSpaces);

  // The keys of the extra data of the session, by tab: its space, and whether
  // it's only pinned there, which isn't empty if it is.
  static constexpr char kSpaceKey[] = "punku.space";
  static constexpr char kPinnedInSpaceKey[] = "punku.pinned_in_space";
  using SessionData = std::map<std::string, std::string>;

  virtual ~TabSpaces() = default;

  // Returns whether `tab` is in a space other than the one its window shows.
  static bool IsTabHidden(const tabs::TabInterface* tab);

  // Returns the first index from `index`, going forward or backward by `step`,
  // that isn't the one of a hidden tab. It can be past the ends of `model`.
  static int SkipHiddenTabs(const TabStripModel* model, int index, int step);

  // Runs a command from space_commands.h. Does nothing in a window without
  // spaces.
  static void RunCommand(BrowserWindowInterface* browser, int command_id);

  // Returns the menu to move `tabs` to another space, or null if they can't.
  static std::unique_ptr<ui::SimpleMenuModel> CreateMoveMenu(
      const std::vector<tabs::TabHandle>& tabs);

  // Returns the text of the menu item that pins `tabs` only in their space, or
  // in every space if they already are. There's no value if it isn't shown.
  static std::optional<int> GetPinInSpaceLabel(
      const std::vector<tabs::TabHandle>& tabs);

  // Runs that item. Returns whether there are tabs that still have to be
  // pinned, which are only pinned in their space once they are.
  static bool TogglePinnedInSpace(const std::vector<tabs::TabHandle>& tabs);

  // Returns where a new tab of the space that `browser` shows has to open, if
  // the space decides it.
  static std::optional<content::StoragePartitionConfig> GetNewTabPartition(
      BrowserWindowInterface* browser);

  // Returns what the session has to remember about the tab with `contents`.
  static SessionData GetSessionData(content::WebContents* contents);

  // Holds what the session remembered until the restored tab is in a window,
  // and gives it back, which can only be done once. It's empty for other tabs.
  static void StashSessionData(content::WebContents* contents,
                               const SessionData& extra_data);
  static SessionData TakeSessionData(content::WebContents* contents);

  // Takes `group`, which `browser` has just reopened, to the space that the
  // session remembered for one of its tabs. Saved groups reopen from a copy
  // that doesn't know about spaces.
  static void RestoreGroup(BrowserWindowInterface* browser,
                           const std::optional<tab_groups::TabGroupId>& group,
                           const SessionData& extra_data);

 protected:
  virtual void MoveTabsTo(const std::string& space,
                          const std::vector<tabs::TabHandle>& tabs) = 0;
  virtual bool IsHidden(const tabs::TabInterface* tab) const = 0;
  virtual void Run(int command_id) = 0;
  virtual std::unique_ptr<ui::SimpleMenuModel> CreateMenuToMove(
      const std::vector<tabs::TabHandle>& tabs) = 0;
  virtual std::optional<int> GetPinLabel(
      const std::vector<tabs::TabHandle>& tabs) const = 0;
  virtual bool TogglePins(const std::vector<tabs::TabHandle>& tabs) = 0;
  virtual std::optional<content::StoragePartitionConfig> GetPartition()
      const = 0;
  virtual SessionData GetData(const tabs::TabInterface* tab) const = 0;

 private:
  static const TabSpaces* From(const tabs::TabInterface* tab);
  static TabSpaces* From(const std::vector<tabs::TabHandle>& tabs);
};

}  // namespace punku

#endif  // CHROME_BROWSER_UI_PUNKU_SPACES_TAB_SPACES_H_
