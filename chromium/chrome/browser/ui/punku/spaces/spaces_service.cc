// Copyright 2026 The Punku Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/punku/spaces/spaces_service.h"

#include <algorithm>
#include <utility>

#include "base/containers/map_util.h"
#include "base/feature_list.h"
#include "base/strings/string_number_conversions.h"
#include "base/strings/utf_string_conversions.h"
#include "base/types/optional_util.h"
#include "base/uuid.h"
#include "base/values.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/ui/browser_manager_service_factory.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/punku/spaces/space_icons.h"
#include "chrome/browser/ui/punku/spaces/window_spaces.h"
#include "chrome/browser/ui/tabs/helium_pins_list.h"
#include "chrome/common/pref_names.h"
#include "chrome/grit/generated_resources.h"
#include "components/pref_registry/pref_registry_syncable.h"
#include "components/prefs/pref_service.h"
#include "ui/base/l10n/l10n_util.h"

namespace punku {

namespace {

// Turns spaces off with --disable-features=PunkuSpaces. The spaces and what the
// session knows about them stay for when they're turned on again.
BASE_FEATURE(kPunkuSpaces, base::FEATURE_ENABLED_BY_DEFAULT);

constexpr char kSpacesPref[] = "punku.spaces.list";
constexpr char kIdKey[] = "id";
constexpr char kNameKey[] = "name";
constexpr char kIconKey[] = "icon";
constexpr char kContainerKey[] = "container";

constexpr char kPinsPref[] = "punku.spaces.pins";

constexpr char kFirstSpaceId[] = "default";

}  // namespace

SpacesService::SpacesService(Profile* profile) : profile_(*profile) {
  Load();
  observation_.Observe(ProfileBrowserCollection::GetForProfile(profile));
}

SpacesService::~SpacesService() = default;

std::optional<size_t> SpacesService::GetIndex(std::string_view id) const {
  const auto it = std::ranges::find(spaces_, id, &Space::id);
  if (it == spaces_.end()) {
    return std::nullopt;
  }
  return it - spaces_.begin();
}

std::u16string SpacesService::GetDisplayName(size_t index) const {
  const std::u16string& name = spaces_[index].name;
  return name.empty()
             ? l10n_util::GetStringFUTF16(IDS_PUNKU_SPACES_UNNAMED,
                                          base::NumberToString16(index + 1))
             : name;
}

std::string SpacesService::Add(Space space) {
  space.id = base::Uuid::GenerateRandomV4().AsLowercaseString();
  spaces_.push_back(space);
  OnChanged();
  return space.id;
}

void SpacesService::Edit(const Space& space) {
  if (const std::optional<size_t> index = GetIndex(space.id)) {
    spaces_[*index] = space;
    OnChanged();
  }
}

void SpacesService::Move(std::string_view id, int offset) {
  const std::optional<size_t> index = GetIndex(id);
  // A negative result is past the end too.
  const size_t target = index.value_or(0) + offset;
  if (index && target < spaces_.size()) {
    std::swap(spaces_[*index], spaces_[target]);
    OnChanged();
  }
}

void SpacesService::Remove(std::string_view id) {
  const std::optional<size_t> index = GetIndex(id);
  if (!index || spaces_.size() == 1) {
    return;
  }
  const std::string removed = spaces_[*index].id;
  spaces_.erase(spaces_.begin() + *index);
  const std::string heir = spaces_[*index > 0 ? *index - 1 : 0].id;
  for (auto& [pin, space] : pin_spaces_) {
    if (space == removed) {
      space = heir;
    }
  }
  SavePinSpaces();
  for (const auto& [browser, window] : windows_) {
    window->ReplaceSpace(removed, heir);
  }
  OnChanged();
}

std::optional<std::string> SpacesService::GetPinSpace(
    const std::string& pin) const {
  return base::OptionalFromPtr(base::FindOrNull(pin_spaces_, pin));
}

void SpacesService::SetPinSpaces(
    const std::map<std::string, std::string>& spaces) {
  const std::map<std::string, std::string> old_spaces = pin_spaces_;
  for (const auto& [pin, space] : spaces) {
    pin_spaces_[pin] = space;
  }
  if (pin_spaces_ != old_spaces) {
    SavePinSpaces();
    for (const auto& [browser, window] : windows_) {
      window->SyncPins();
    }
  }
}

WindowSpaces* SpacesService::GetOrCreate(BrowserWindowInterface* browser) {
  if (browser->GetType() != BrowserWindowInterface::Type::TYPE_NORMAL) {
    return nullptr;
  }
  std::unique_ptr<WindowSpaces>& window = windows_[browser];
  if (!window) {
    window = std::make_unique<WindowSpaces>(this, browser);
  }
  return window.get();
}

std::string SpacesService::GetInitialSpace() {
  std::string space = spaces_.front().id;
  ProfileBrowserCollection::GetForProfile(&profile_.get())
      ->ForEach(
          [this, &space](BrowserWindowInterface* browser) {
            // The new window may already be here, but not have spaces yet.
            const auto it = windows_.find(browser);
            if (it == windows_.end() || !it->second) {
              return true;
            }
            space = it->second->active_space();
            return false;
          },
          BrowserCollection::Order::kActivation);
  return space;
}

void SpacesService::Shutdown() {
  observation_.Reset();
  windows_.clear();
}

void SpacesService::OnBrowserCreated(BrowserWindowInterface* browser) {
  GetOrCreate(browser);
}

void SpacesService::OnBrowserClosed(BrowserWindowInterface* browser) {
  windows_.erase(browser);
}

void SpacesService::Load() {
  for (const base::Value& value : profile_->GetPrefs()->GetList(kSpacesPref)) {
    const base::DictValue* const dict = value.GetIfDict();
    const std::string* const id = dict ? dict->FindString(kIdKey) : nullptr;
    if (!id || id->empty() || GetIndex(*id)) {
      continue;
    }
    const std::string* const name = dict->FindString(kNameKey);
    const std::string* const icon = dict->FindString(kIconKey);
    spaces_.push_back(
        {.id = *id,
         .name = name ? base::UTF8ToUTF16(*name) : std::u16string(),
         .icon = icon ? *icon : std::string(),
         .container = base::OptionalFromPtr(dict->FindString(kContainerKey))});
  }
  if (spaces_.empty()) {
    spaces_.push_back({.id = kFirstSpaceId, .icon = kFirstSpaceIcon});
  }

  // Forgets the pins that no longer exist.
  helium_pins::PinList pins = helium_pins::PinList::FromPref(
      profile_->GetPrefs()->GetList(prefs::kPinnedTabs));
  for (const auto [pin, space] : profile_->GetPrefs()->GetDict(kPinsPref)) {
    if (space.is_string() && pins.Find(pin) != pins.end()) {
      pin_spaces_[pin] = space.GetString();
    }
  }
}

void SpacesService::OnChanged() {
  base::ListValue list;
  for (const Space& space : spaces_) {
    base::DictValue dict = base::DictValue()
                               .Set(kIdKey, space.id)
                               .Set(kNameKey, space.name)
                               .Set(kIconKey, space.icon);
    if (space.container) {
      dict.Set(kContainerKey, *space.container);
    }
    list.Append(std::move(dict));
  }
  profile_->GetPrefs()->SetList(kSpacesPref, std::move(list));

  for (const auto& [browser, window] : windows_) {
    window->NotifyChanged();
  }
}

void SpacesService::SavePinSpaces() {
  base::DictValue dict;
  for (const auto& [pin, space] : pin_spaces_) {
    dict.Set(pin, space);
  }
  profile_->GetPrefs()->SetDict(kPinsPref, std::move(dict));
}

// static
SpacesService* SpacesServiceFactory::GetForProfile(Profile* profile) {
  return static_cast<SpacesService*>(
      GetInstance()->GetServiceForBrowserContext(profile, /*create=*/true));
}

// static
SpacesServiceFactory* SpacesServiceFactory::GetInstance() {
  static base::NoDestructor<SpacesServiceFactory> instance;
  return instance.get();
}

SpacesServiceFactory::SpacesServiceFactory()
    : ProfileKeyedServiceFactory("PunkuSpacesService") {
  DependsOn(BrowserManagerServiceFactory::GetInstance());
}

SpacesServiceFactory::~SpacesServiceFactory() = default;

std::unique_ptr<KeyedService>
SpacesServiceFactory::BuildServiceInstanceForBrowserContext(
    content::BrowserContext* context) const {
  if (!base::FeatureList::IsEnabled(kPunkuSpaces)) {
    return nullptr;
  }
  return std::make_unique<SpacesService>(Profile::FromBrowserContext(context));
}

void SpacesServiceFactory::RegisterProfilePrefs(
    user_prefs::PrefRegistrySyncable* registry) {
  registry->RegisterListPref(kSpacesPref);
  registry->RegisterDictionaryPref(kPinsPref);
}

bool SpacesServiceFactory::ServiceIsCreatedWithBrowserContext() const {
  return true;
}

bool SpacesServiceFactory::ServiceIsNULLWhileTesting() const {
  return true;
}

}  // namespace punku
