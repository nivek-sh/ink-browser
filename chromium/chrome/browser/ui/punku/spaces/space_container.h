// Copyright 2026 The Punku Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_PUNKU_SPACES_SPACE_CONTAINER_H_
#define CHROME_BROWSER_UI_PUNKU_SPACES_SPACE_CONTAINER_H_

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "ui/base/models/simple_combobox_model.h"

class Profile;

namespace content {
class StoragePartitionConfig;
}  // namespace content

namespace punku {

struct Space;

// Returns where the new tabs of `space` open, if it decides it. It doesn't if
// containers are off, or if someone has removed the one that it had.
std::optional<content::StoragePartitionConfig> GetSpacePartition(
    Profile* profile,
    const Space& space);

// The containers to choose from for a space. It starts with the one that it
// has.
class SpaceContainerModel : public ui::SimpleComboboxModel {
 public:
  // Returns null if there's nothing to choose.
  static std::unique_ptr<SpaceContainerModel> MaybeCreate(Profile* profile,
                                                          const Space& space,
                                                          float scale_factor);
  ~SpaceContainerModel() override;

  // Returns what to save in the space for the item at `index`.
  const std::optional<std::string>& GetValueAt(size_t index) const {
    return values_[index];
  }

  // ui::SimpleComboboxModel:
  std::optional<size_t> GetDefaultIndex() const override;

 private:
  SpaceContainerModel(std::vector<Item> items,
                      std::vector<std::optional<std::string>> values,
                      const std::optional<std::string>& selected);

  const std::vector<std::optional<std::string>> values_;
  size_t selected_ = 0;
};

}  // namespace punku

#endif  // CHROME_BROWSER_UI_PUNKU_SPACES_SPACE_CONTAINER_H_
