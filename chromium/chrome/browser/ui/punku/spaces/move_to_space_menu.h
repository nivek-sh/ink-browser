// Copyright 2026 The Punku Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_PUNKU_SPACES_MOVE_TO_SPACE_MENU_H_
#define CHROME_BROWSER_UI_PUNKU_SPACES_MOVE_TO_SPACE_MENU_H_

#include <string>
#include <vector>

#include "base/memory/raw_ref.h"
#include "base/memory/weak_ptr.h"
#include "components/tabs/public/tab_interface.h"
#include "ui/menus/simple_menu_model.h"

class BrowserWindowInterface;

namespace punku {

class WindowSpaces;

// The submenu of a tab's menu to move it, and the other selected ones, to
// another space.
class MoveToSpaceMenu : public ui::SimpleMenuModel,
                        public ui::SimpleMenuModel::Delegate {
 public:
  MoveToSpaceMenu(BrowserWindowInterface* browser,
                  WindowSpaces* spaces,
                  std::vector<tabs::TabHandle> tabs);
  ~MoveToSpaceMenu() override;

 private:
  // ui::SimpleMenuModel::Delegate:
  void ExecuteCommand(int command_id, int event_flags) override;
  bool GetAcceleratorForCommandId(int command_id,
                                  ui::Accelerator* accelerator) const override;

  const raw_ref<BrowserWindowInterface> browser_;
  const base::WeakPtr<WindowSpaces> spaces_;
  const std::vector<tabs::TabHandle> tabs_;
  // The ids of the spaces, in the order of their items.
  std::vector<std::string> space_ids_;
};

}  // namespace punku

#endif  // CHROME_BROWSER_UI_PUNKU_SPACES_MOVE_TO_SPACE_MENU_H_
