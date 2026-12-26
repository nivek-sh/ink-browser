// Copyright 2026 The Punku Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_PUNKU_SPACES_SPACES_SERVICE_H_
#define CHROME_BROWSER_UI_PUNKU_SPACES_SPACES_SERVICE_H_

#include <cstddef>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "base/memory/raw_ref.h"
#include "base/no_destructor.h"
#include "base/scoped_observation.h"
#include "chrome/browser/profiles/profile_keyed_service_factory.h"
#include "chrome/browser/ui/browser_window/public/browser_collection_observer.h"
#include "chrome/browser/ui/browser_window/public/profile_browser_collection.h"
#include "components/keyed_service/core/keyed_service.h"

class BrowserWindowInterface;
class Profile;

namespace punku {

class WindowSpaces;

struct Space {
  // Never changes, unlike the name. Tabs refer to it.
  std::string id;
  // Empty until someone gives it one.
  std::u16string name;
  // One of the ids in space_icons.h.
  std::string icon;
  // The id of the container that its new tabs open in, or an empty string for
  // none. Without a value, it's the one for all new tabs, from the settings.
  std::optional<std::string> container;
};

// The spaces of a profile, which all of its normal windows share, although each
// window shows its own tabs of them. There's always at least one.
class SpacesService : public KeyedService, public BrowserCollectionObserver {
 public:
  explicit SpacesService(Profile* profile);
  SpacesService(const SpacesService&) = delete;
  SpacesService& operator=(const SpacesService&) = delete;
  ~SpacesService() override;

  const std::vector<Space>& spaces() const { return spaces_; }

  // Returns the position of the space in spaces(), if it still exists.
  std::optional<size_t> GetIndex(std::string_view id) const;

  // Returns the name to show for the space at `index`.
  std::u16string GetDisplayName(size_t index) const;

  // Adds a space at the end, and returns the id that it gives it.
  std::string Add(Space space);
  // Replaces the space with the same id.
  void Edit(const Space& space);
  void Move(std::string_view id, int offset);

  // Its tabs go to the space next to it. Does nothing with the last space.
  void Remove(std::string_view id);

  // Which space the pins of Helium's list are in, by their ids. It's an empty
  // string for the ones that were put in every space, and there's no value for
  // the ones that nobody has decided about, which are in every space too.
  std::optional<std::string> GetPinSpace(const std::string& pin) const;
  void SetPinSpaces(const std::map<std::string, std::string>& spaces);

  // Returns null for windows without spaces, like popups and apps.
  WindowSpaces* GetOrCreate(BrowserWindowInterface* browser);

  // Returns the space that a new window starts with.
  std::string GetInitialSpace();

  // KeyedService:
  void Shutdown() override;

 private:
  // BrowserCollectionObserver:
  void OnBrowserCreated(BrowserWindowInterface* browser) override;
  void OnBrowserClosed(BrowserWindowInterface* browser) override;

  void Load();
  // Saves the spaces, and tells the windows.
  void OnChanged();
  void SavePinSpaces();

  const raw_ref<Profile> profile_;
  std::vector<Space> spaces_;
  std::map<std::string, std::string> pin_spaces_;
  std::map<BrowserWindowInterface*, std::unique_ptr<WindowSpaces>> windows_;
  base::ScopedObservation<ProfileBrowserCollection, BrowserCollectionObserver>
      observation_{this};
};

class SpacesServiceFactory : public ProfileKeyedServiceFactory {
 public:
  // Returns null for incognito and guest profiles, and when spaces are off.
  static SpacesService* GetForProfile(Profile* profile);
  static SpacesServiceFactory* GetInstance();

 private:
  friend class base::NoDestructor<SpacesServiceFactory>;
  SpacesServiceFactory();
  ~SpacesServiceFactory() override;

  // ProfileKeyedServiceFactory:
  std::unique_ptr<KeyedService> BuildServiceInstanceForBrowserContext(
      content::BrowserContext* context) const override;
  void RegisterProfilePrefs(
      user_prefs::PrefRegistrySyncable* registry) override;
  bool ServiceIsCreatedWithBrowserContext() const override;
  bool ServiceIsNULLWhileTesting() const override;
};

}  // namespace punku

#endif  // CHROME_BROWSER_UI_PUNKU_SPACES_SPACES_SERVICE_H_
