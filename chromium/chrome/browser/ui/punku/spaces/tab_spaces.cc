// Copyright 2026 The Punku Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/punku/spaces/tab_spaces.h"

#include <utility>

#include "base/containers/map_util.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/tabs/tab_strip_model.h"
#include "content/public/browser/web_contents.h"
#include "content/public/browser/web_contents_user_data.h"
#include "ui/menus/simple_menu_model.h"

namespace punku {

namespace {

class RestoredSpace : public content::WebContentsUserData<RestoredSpace> {
 public:
  ~RestoredSpace() override = default;

  const std::string& id() const { return id_; }

 private:
  friend class content::WebContentsUserData<RestoredSpace>;

  RestoredSpace(content::WebContents* contents, std::string id)
      : content::WebContentsUserData<RestoredSpace>(*contents),
        id_(std::move(id)) {}

  const std::string id_;

  WEB_CONTENTS_USER_DATA_KEY_DECL();
};

WEB_CONTENTS_USER_DATA_KEY_IMPL(RestoredSpace);

}  // namespace

DEFINE_USER_DATA(TabSpaces);

// static
bool TabSpaces::IsTabHidden(const tabs::TabInterface* tab) {
  const TabSpaces* const spaces = From(tab);
  return spaces && spaces->IsHidden(tab);
}

// static
int TabSpaces::SkipHiddenTabs(const TabStripModel* model, int index, int step) {
  while (model->ContainsIndex(index) &&
         IsTabHidden(model->GetTabAtIndex(index))) {
    index += step;
  }
  return index;
}

// static
void TabSpaces::RunCommand(BrowserWindowInterface* browser, int command_id) {
  if (TabSpaces* const spaces = Get(browser->GetUnownedUserDataHost())) {
    spaces->Run(command_id);
  }
}

// static
std::unique_ptr<ui::SimpleMenuModel> TabSpaces::CreateMoveMenu(
    const std::vector<tabs::TabHandle>& tabs) {
  tabs::TabInterface* const tab = tabs.empty() ? nullptr : tabs.front().Get();
  BrowserWindowInterface* const browser =
      tab ? tab->GetBrowserWindowInterface() : nullptr;
  TabSpaces* const spaces =
      browser ? Get(browser->GetUnownedUserDataHost()) : nullptr;
  return spaces ? spaces->CreateMenuToMove(tabs) : nullptr;
}

// static
std::map<std::string, std::string> TabSpaces::GetSessionData(
    content::WebContents* contents) {
  const tabs::TabInterface* const tab =
      tabs::TabInterface::MaybeGetFromContents(contents);
  const TabSpaces* const spaces = From(tab);
  const std::string id = spaces ? spaces->GetKnownSpace(tab) : std::string();
  if (id.empty()) {
    return {};
  }
  return {{kSessionKey, id}};
}

// static
void TabSpaces::StashSessionData(
    content::WebContents* contents,
    const std::map<std::string, std::string>& extra_data) {
  if (const std::string* const id =
          base::FindOrNull(extra_data, std::string(kSessionKey))) {
    RestoredSpace::CreateForWebContents(contents, *id);
  }
}

// static
std::string TabSpaces::TakeRestoredSpace(content::WebContents* contents) {
  const RestoredSpace* const space = RestoredSpace::FromWebContents(contents);
  const std::string id = space ? space->id() : std::string();
  contents->RemoveUserData(RestoredSpace::UserDataKey());
  return id;
}

// static
void TabSpaces::RestoreGroup(
    BrowserWindowInterface* browser,
    const std::optional<tab_groups::TabGroupId>& group,
    const std::map<std::string, std::string>& extra_data) {
  TabSpaces* const spaces = Get(browser->GetUnownedUserDataHost());
  const std::string* const id =
      base::FindOrNull(extra_data, std::string(kSessionKey));
  if (!spaces || !group || !id) {
    return;
  }
  std::vector<tabs::TabHandle> tabs;
  for (tabs::TabInterface* tab : *browser->GetTabStripModel()) {
    if (tab->GetGroup() == group) {
      tabs.push_back(tab->GetHandle());
    }
  }
  spaces->MoveTabsTo(*id, tabs);
}

// static
const TabSpaces* TabSpaces::From(const tabs::TabInterface* tab) {
  // Tabs that are between windows, like the ones being dragged, have none.
  const BrowserWindowInterface* const browser =
      tab ? tab->GetBrowserWindowInterface() : nullptr;
  return browser ? Get(browser->GetUnownedUserDataHost()) : nullptr;
}

}  // namespace punku
