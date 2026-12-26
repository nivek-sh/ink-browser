// Copyright 2026 The Punku Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_PUNKU_SPACES_SPACES_MENU_H_
#define CHROME_BROWSER_UI_PUNKU_SPACES_SPACES_MENU_H_

#include <string>
#include <vector>

#include "base/memory/raw_ref.h"
#include "base/memory/weak_ptr.h"
#include "ui/menus/simple_menu_model.h"

class BrowserWindowInterface;

namespace punku {

class WindowSpaces;

// The menu to edit a space. It can start with the list of spaces to switch to
// one, for the layouts that only show the active one.
class SpacesMenu : public ui::SimpleMenuModel,
                   public ui::SimpleMenuModel::Delegate {
 public:
  // How the spaces are placed, to say where moving one takes it.
  enum class Order { kRow, kColumn, kMenu };

  SpacesMenu(BrowserWindowInterface* browser,
             WindowSpaces* spaces,
             std::string space,
             Order order);
  ~SpacesMenu() override;

 private:
  // ui::SimpleMenuModel::Delegate:
  void ExecuteCommand(int command_id, int event_flags) override;
  bool IsCommandIdEnabled(int command_id) const override;
  bool GetAcceleratorForCommandId(int command_id,
                                  ui::Accelerator* accelerator) const override;

  void AddSpaces(const WindowSpaces& spaces);

  const raw_ref<BrowserWindowInterface> browser_;
  const base::WeakPtr<WindowSpaces> spaces_;
  // The one that the commands are about.
  const std::string space_;
  // The ids of the spaces, in the order of their items.
  std::vector<std::string> space_ids_;
};

}  // namespace punku

#endif  // CHROME_BROWSER_UI_PUNKU_SPACES_SPACES_MENU_H_
