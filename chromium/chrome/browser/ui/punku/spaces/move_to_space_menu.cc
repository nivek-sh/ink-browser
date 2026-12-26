// Copyright 2026 The Punku Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/punku/spaces/move_to_space_menu.h"

#include <utility>

#include "chrome/browser/ui/punku/spaces/space_commands.h"
#include "chrome/browser/ui/punku/spaces/space_icons.h"
#include "chrome/browser/ui/punku/spaces/spaces_service.h"
#include "chrome/browser/ui/punku/spaces/window_spaces.h"
#include "chrome/browser/ui/views/frame/browser_view.h"
#include "chrome/grit/generated_resources.h"
#include "ui/base/models/image_model.h"
#include "ui/color/color_id.h"

namespace punku {

namespace {

// Views look an item up by its command in the whole menu, so they can't be the
// same as the tab's other ones. Nothing else uses the numbers after the
// commands of the spaces.
constexpr int kNewSpace = 34600;
constexpr int kFirstSpace = 34601;

}  // namespace

MoveToSpaceMenu::MoveToSpaceMenu(BrowserWindowInterface* browser,
                                 WindowSpaces* spaces,
                                 std::vector<tabs::TabHandle> tabs)
    : ui::SimpleMenuModel(this),
      browser_(*browser),
      spaces_(spaces->GetWeakPtr()),
      tabs_(std::move(tabs)) {
  const SpacesService& service = spaces->service();
  for (size_t i = 0; i < service.spaces().size(); ++i) {
    const Space& space = service.spaces()[i];
    space_ids_.push_back(space.id);
    if (space.id != spaces->active_space()) {
      AddItemWithIcon(kFirstSpace + i, service.GetDisplayName(i),
                      ui::ImageModel::FromVectorIcon(
                          *GetSpaceIcon(space.icon).icon, ui::kColorMenuIcon,
                          ui::SimpleMenuModel::kDefaultIconSize));
      SetMayHaveMnemonicsAt(GetItemCount() - 1, false);
    }
  }
  if (GetItemCount() > 0) {
    AddSeparator(ui::NORMAL_SEPARATOR);
  }
  AddItemWithStringId(kNewSpace, IDS_PUNKU_SPACES_NEW);
}

MoveToSpaceMenu::~MoveToSpaceMenu() = default;

void MoveToSpaceMenu::ExecuteCommand(int command_id, int event_flags) {
  if (!spaces_) {
    return;
  }
  if (command_id == kNewSpace) {
    spaces_->ShowNewSpaceEditor(tabs_);
  } else {
    spaces_->MoveTabsTo(space_ids_[command_id - kFirstSpace], tabs_);
  }
}

bool MoveToSpaceMenu::GetAcceleratorForCommandId(
    int command_id,
    ui::Accelerator* accelerator) const {
  const int index = command_id - kFirstSpace;
  const BrowserView* const browser_view =
      BrowserView::GetBrowserViewForBrowser(&browser_.get());
  return index >= 0 && index < kNumberedSpaces && browser_view &&
         browser_view->GetAccelerator(kMoveTabToSpaceCommand + index,
                                      accelerator);
}

}  // namespace punku
