// Copyright 2026 The Punku Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/punku/spaces/space_container.h"

#include <algorithm>
#include <utility>

#include "base/feature_list.h"
#include "base/memory/ptr_util.h"
#include "base/strings/utf_string_conversions.h"
#include "brave/browser/containers/container_specifier_utils.h"
#include "brave/browser/containers/containers_service_factory.h"
#include "brave/browser/ui/containers/container_model.h"
#include "brave/components/containers/core/browser/container_specifier.h"
#include "brave/components/containers/core/browser/containers_service.h"
#include "brave/components/containers/core/common/features.h"
#include "brave/components/containers/core/mojom/containers.mojom.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/ui/punku/spaces/spaces_service.h"
#include "chrome/grit/generated_resources.h"
#include "content/public/browser/storage_partition_config.h"
#include "ui/base/l10n/l10n_util.h"
#include "ui/base/models/image_model.h"

namespace punku {

namespace {

// Returns null if containers are off.
containers::ContainersService* GetContainersService(Profile* profile) {
  containers::ContainersService* const service =
      base::FeatureList::IsEnabled(containers::features::kContainers)
          ? ContainersServiceFactory::GetForProfile(profile)
          : nullptr;
  return service && service->ShouldShowContainerControls() ? service : nullptr;
}

}  // namespace

std::optional<content::StoragePartitionConfig> GetSpacePartition(
    Profile* profile,
    const Space& space) {
  containers::ContainersService* const service = GetContainersService(profile);
  if (!service || !space.container) {
    return std::nullopt;
  }
  if (space.container->empty()) {
    return content::StoragePartitionConfig::CreateDefault(profile);
  }
  const bool exists = std::ranges::contains(
      service->GetContainers(), *space.container,
      [](const containers::mojom::ContainerPtr& container) {
        return container->id;
      });
  return exists ? containers::GetStoragePartitionConfigForContainerSpecifier(
                      profile, containers::ContainerId(*space.container))
                : std::nullopt;
}

// static
std::unique_ptr<SpaceContainerModel> SpaceContainerModel::MaybeCreate(
    Profile* profile,
    const Space& space,
    float scale_factor) {
  const containers::ContainersService* const service =
      GetContainersService(profile);
  if (!service) {
    return nullptr;
  }
  const std::vector<containers::ContainerModel> containers =
      containers::GetContainerModels(*service, {}, scale_factor);
  if (containers.empty()) {
    return nullptr;
  }

  std::vector<Item> items;
  std::vector<std::optional<std::string>> values;
  items.emplace_back(
      l10n_util::GetStringUTF16(IDS_PUNKU_SPACES_CONTAINER_DEFAULT));
  values.emplace_back(std::nullopt);
  items.emplace_back(
      l10n_util::GetStringUTF16(IDS_PUNKU_SPACES_CONTAINER_NONE));
  values.emplace_back(std::string());
  for (const containers::ContainerModel& container : containers) {
    items.emplace_back(base::UTF8ToUTF16(container.name()), std::u16string(),
                       container.icon());
    values.emplace_back(container.id());
  }
  return base::WrapUnique(new SpaceContainerModel(
      std::move(items), std::move(values), space.container));
}

SpaceContainerModel::SpaceContainerModel(
    std::vector<Item> items,
    std::vector<std::optional<std::string>> values,
    const std::optional<std::string>& selected)
    : ui::SimpleComboboxModel(std::move(items)), values_(std::move(values)) {
  const auto it = std::ranges::find(values_, selected);
  if (it != values_.end()) {
    selected_ = it - values_.begin();
  }
}

SpaceContainerModel::~SpaceContainerModel() = default;

std::optional<size_t> SpaceContainerModel::GetDefaultIndex() const {
  return selected_;
}

}  // namespace punku
