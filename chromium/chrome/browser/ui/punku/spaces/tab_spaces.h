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

  // The key of the space of a tab in the extra data of the session.
  static constexpr char kSessionKey[] = "punku.space";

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

  // Returns what the session has to remember about the tab with `contents`.
  static std::map<std::string, std::string> GetSessionData(
      content::WebContents* contents);

  // Holds what the session remembered until the restored tab is in a window,
  // and gives it back, which can only be done once. It's empty for other tabs.
  static void StashSessionData(
      content::WebContents* contents,
      const std::map<std::string, std::string>& extra_data);
  static std::string TakeRestoredSpace(content::WebContents* contents);

  // Takes `group`, which `browser` has just reopened, to the space that the
  // session remembered for one of its tabs. Saved groups reopen from a copy
  // that doesn't know about spaces.
  static void RestoreGroup(
      BrowserWindowInterface* browser,
      const std::optional<tab_groups::TabGroupId>& group,
      const std::map<std::string, std::string>& extra_data);

 protected:
  virtual void MoveTabsTo(const std::string& space,
                          const std::vector<tabs::TabHandle>& tabs) = 0;
  virtual bool IsHidden(const tabs::TabInterface* tab) const = 0;
  virtual void Run(int command_id) = 0;
  virtual std::unique_ptr<ui::SimpleMenuModel> CreateMenuToMove(
      const std::vector<tabs::TabHandle>& tabs) = 0;
  // Returns the space of `tab`, or an empty string if it isn't known yet.
  virtual std::string GetKnownSpace(const tabs::TabInterface* tab) const = 0;

 private:
  static const TabSpaces* From(const tabs::TabInterface* tab);
};

}  // namespace punku

#endif  // CHROME_BROWSER_UI_PUNKU_SPACES_TAB_SPACES_H_
