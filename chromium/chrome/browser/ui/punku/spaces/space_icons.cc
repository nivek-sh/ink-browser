// Copyright 2026 The Punku Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/punku/spaces/space_icons.h"

#include <algorithm>

#include "base/no_destructor.h"
#include "chrome/app/vector_icons/vector_icons.h"
#include "chrome/grit/generated_resources.h"
#include "components/vector_icons/vector_icons.h"
#include "ui/gfx/vector_icon_types.h"

namespace punku {

base::span<const SpaceIcon> GetSpaceIcons() {
  // They're Chromium's, so that they look like the rest of the browser.
  static const base::NoDestructor<std::vector<SpaceIcon>> icons({
      {kFirstSpaceIcon, raw_ref(vector_icons::kHomeIcon),
       IDS_PUNKU_SPACES_ICON_HOME},
      {"work", raw_ref(vector_icons::kWorkIcon), IDS_PUNKU_SPACES_ICON_WORK},
      {"study", raw_ref(kMenuBookIcon), IDS_PUNKU_SPACES_ICON_STUDY},
      {"person", raw_ref(vector_icons::kAccountCircleIcon),
       IDS_PUNKU_SPACES_ICON_PERSON},
      {"people", raw_ref(kGroupCustomIcon), IDS_PUNKU_SPACES_ICON_PEOPLE},
      {"code", raw_ref(vector_icons::kCodeIcon), IDS_PUNKU_SPACES_ICON_CODE},
      {"science", raw_ref(vector_icons::kScienceIcon),
       IDS_PUNKU_SPACES_ICON_SCIENCE},
      {"ideas", raw_ref(vector_icons::kLightbulb2Icon),
       IDS_PUNKU_SPACES_ICON_IDEAS},
      {"shopping", raw_ref(vector_icons::kShoppingBagIcon),
       IDS_PUNKU_SPACES_ICON_SHOPPING},
      {"money", raw_ref(vector_icons::kPaymentsIcon),
       IDS_PUNKU_SPACES_ICON_MONEY},
      {"travel", raw_ref(vector_icons::kFlightIcon),
       IDS_PUNKU_SPACES_ICON_TRAVEL},
      {"places", raw_ref(vector_icons::kLocationOnIcon),
       IDS_PUNKU_SPACES_ICON_PLACES},
      {"games", raw_ref(vector_icons::kVideogameAssetIcon),
       IDS_PUNKU_SPACES_ICON_GAMES},
      {"music", raw_ref(vector_icons::kHeadphonesIcon),
       IDS_PUNKU_SPACES_ICON_MUSIC},
      {"photos", raw_ref(vector_icons::kPhotoIcon),
       IDS_PUNKU_SPACES_ICON_PHOTOS},
      {"videos", raw_ref(vector_icons::kVideoLibraryIcon),
       IDS_PUNKU_SPACES_ICON_VIDEOS},
      {"mail", raw_ref(vector_icons::kMailIcon), IDS_PUNKU_SPACES_ICON_MAIL},
      {"chat", raw_ref(vector_icons::kChatIcon), IDS_PUNKU_SPACES_ICON_CHAT},
      {"calendar", raw_ref(vector_icons::kCalendarTodayIcon),
       IDS_PUNKU_SPACES_ICON_CALENDAR},
      {"star", raw_ref(kStarIcon), IDS_PUNKU_SPACES_ICON_STAR},
      {"party", raw_ref(vector_icons::kCelebrationIcon),
       IDS_PUNKU_SPACES_ICON_PARTY},
      {"pets", raw_ref(vector_icons::kPetsIcon), IDS_PUNKU_SPACES_ICON_PETS},
      {"web", raw_ref(vector_icons::kGlobeIcon), IDS_PUNKU_SPACES_ICON_WEB},
      {"rocket", raw_ref(kRocketLaunchIcon), IDS_PUNKU_SPACES_ICON_ROCKET},
  });
  return *icons;
}

const SpaceIcon& GetSpaceIcon(std::string_view id) {
  const base::span<const SpaceIcon> icons = GetSpaceIcons();
  const auto it = std::ranges::find(icons, id, &SpaceIcon::id);
  return it != icons.end() ? *it : icons.front();
}

std::string GetUnusedSpaceIcon(const std::vector<std::string>& used) {
  for (const SpaceIcon& icon : GetSpaceIcons()) {
    if (!std::ranges::contains(used, icon.id)) {
      return std::string(icon.id);
    }
  }
  return kFirstSpaceIcon;
}

}  // namespace punku
