// Copyright 2026 The Punku Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/punku/spaces/space_editor.h"

#include <memory>
#include <utility>
#include <vector>

#include "base/functional/bind.h"
#include "base/memory/raw_ptr.h"
#include "base/strings/string_util.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/punku/spaces/space_container.h"
#include "chrome/browser/ui/punku/spaces/space_icons.h"
#include "chrome/browser/ui/punku/spaces/spaces_service.h"
#include "chrome/browser/ui/views/frame/browser_view.h"
#include "chrome/browser/ui/views/frame/tab_strip_region_view.h"
#include "chrome/browser/ui/views/frame/top_container_view.h"
#include "chrome/browser/ui/views/interaction/browser_elements_views.h"
#include "chrome/grit/generated_resources.h"
#include "ui/accessibility/ax_enums.mojom.h"
#include "ui/base/l10n/l10n_util.h"
#include "ui/base/metadata/metadata_header_macros.h"
#include "ui/base/metadata/metadata_impl_macros.h"
#include "ui/base/models/dialog_model.h"
#include "ui/base/models/image_model.h"
#include "ui/base/ui_base_types.h"
#include "ui/color/color_id.h"
#include "ui/compositor/compositor.h"
#include "ui/gfx/geometry/size.h"
#include "ui/views/accessibility/view_accessibility.h"
#include "ui/views/background.h"
#include "ui/views/bubble/bubble_dialog_delegate_view.h"
#include "ui/views/bubble/bubble_dialog_model_host.h"
#include "ui/views/controls/button/image_button.h"
#include "ui/views/controls/focus_ring.h"
#include "ui/views/controls/highlight_path_generator.h"
#include "ui/views/layout/table_layout.h"
#include "ui/views/widget/widget.h"

namespace punku {

DEFINE_ELEMENT_IDENTIFIER_VALUE(kSpacesElementId);

namespace {

DEFINE_LOCAL_ELEMENT_IDENTIFIER_VALUE(kNameField);
DEFINE_LOCAL_ELEMENT_IDENTIFIER_VALUE(kContainerField);

constexpr int kColumns = 8;
constexpr int kCellSize = 32;
constexpr int kCellRadius = 8;
constexpr int kIconSize = 20;

// One of the icons to choose from. It works like a radio button.
class IconButton : public views::ImageButton {
  METADATA_HEADER(IconButton, views::ImageButton)

 public:
  IconButton(const SpaceIcon& icon, PressedCallback callback)
      : views::ImageButton(std::move(callback)), icon_(icon) {
    const std::u16string name = l10n_util::GetStringUTF16(icon.name);
    SetTooltipText(name);
    GetViewAccessibility().SetName(name);
    GetViewAccessibility().SetRole(ax::mojom::Role::kRadioButton);
    SetPreferredSize(gfx::Size(kCellSize, kCellSize));
    SetImageHorizontalAlignment(ALIGN_CENTER);
    SetImageVerticalAlignment(ALIGN_MIDDLE);
    views::InstallRoundRectHighlightPathGenerator(this, gfx::Insets(),
                                                  kCellRadius);
    views::FocusRing::Install(this);
    // The arrow keys move between the views of a group.
    SetGroup(0);
    SetSelected(false);
  }

  bool selected() const { return selected_; }
  std::string_view icon_id() const { return icon_.id; }

  void SetSelected(bool selected) {
    selected_ = selected;
    SetImageModel(STATE_NORMAL,
                  ui::ImageModel::FromVectorIcon(
                      *icon_.icon,
                      selected ? ui::kColorSysOnTonalContainer : ui::kColorIcon,
                      kIconSize));
    SetBackground(selected ? views::CreateRoundedRectBackground(
                                 ui::kColorSysTonalContainer, kCellRadius)
                           : nullptr);
    UpdateAccessibleCheckedState();
  }

  // views::ImageButton:
  void UpdateAccessibleCheckedState() override {
    GetViewAccessibility().SetCheckedState(
        selected_ ? ax::mojom::CheckedState::kTrue
                  : ax::mojom::CheckedState::kFalse);
  }
  bool IsGroupFocusTraversable() const override { return false; }
  views::View* GetSelectedViewForGroup(int group) override {
    return parent()->GetSelectedViewForGroup(group);
  }

 private:
  const SpaceIcon icon_;
  bool selected_ = false;
};

BEGIN_METADATA(IconButton)
END_METADATA

class IconPicker : public views::View {
  METADATA_HEADER(IconPicker, views::View)

 public:
  using SelectedCallback = base::RepeatingCallback<void(std::string_view)>;

  IconPicker(std::string_view selected, SelectedCallback callback)
      : callback_(std::move(callback)) {
    auto* const layout =
        SetLayoutManager(std::make_unique<views::TableLayout>());
    for (int i = 0; i < kColumns; ++i) {
      layout->AddColumn(views::LayoutAlignment::kCenter,
                        views::LayoutAlignment::kCenter, 1.0f,
                        views::TableLayout::ColumnSize::kFixed, kCellSize, 0);
    }
    const base::span<const SpaceIcon> icons = GetSpaceIcons();
    layout->AddRows((icons.size() + kColumns - 1) / kColumns,
                    views::TableLayout::kFixedSize, kCellSize);

    for (const SpaceIcon& icon : icons) {
      auto* const button = AddChildView(std::make_unique<IconButton>(
          icon, base::BindRepeating(&IconPicker::Select, base::Unretained(this),
                                    icon.id)));
      buttons_.push_back(button);
    }
    Select(GetSpaceIcon(selected).id);

    GetViewAccessibility().SetRole(ax::mojom::Role::kRadioGroup);
    GetViewAccessibility().SetName(
        l10n_util::GetStringUTF16(IDS_PUNKU_SPACES_ICON_LABEL));
  }

  // views::View:
  views::View* GetSelectedViewForGroup(int group) override {
    for (IconButton* button : buttons_) {
      if (button->selected()) {
        return button;
      }
    }
    return nullptr;
  }

  void Select(std::string_view id) {
    for (IconButton* button : buttons_) {
      if (button->selected() != (button->icon_id() == id)) {
        button->SetSelected(!button->selected());
      }
    }
    callback_.Run(id);
  }

 private:
  const SelectedCallback callback_;
  std::vector<raw_ptr<IconButton>> buttons_;
};

BEGIN_METADATA(IconPicker)
END_METADATA

class SpaceEditor : public ui::DialogModelDelegate {
 public:
  SpaceEditor(const Space& space,
              base::OnceCallback<void(const Space&)> accepted,
              std::unique_ptr<ExpandOnHoverLock> tab_strip_lock)
      : space_(space),
        accepted_(std::move(accepted)),
        tab_strip_lock_(std::move(tab_strip_lock)) {}

  void OnIconSelected(std::string_view icon) { space_.icon = icon; }

  void OnAccepted() {
    space_.name = base::TrimWhitespace(
        dialog_model()->GetTextfieldByUniqueId(kNameField)->text(),
        base::TRIM_ALL);
    if (dialog_model()->HasField(kContainerField)) {
      ui::DialogModelCombobox* const field =
          dialog_model()->GetComboboxByUniqueId(kContainerField);
      space_.container =
          static_cast<SpaceContainerModel*>(field->combobox_model())
              ->GetValueAt(field->selected_index());
    }
    std::move(accepted_).Run(space_);
  }

 private:
  Space space_;
  base::OnceCallback<void(const Space&)> accepted_;
  // Keeps a collapsed tab strip that the pointer has expanded as it is.
  const std::unique_ptr<ExpandOnHoverLock> tab_strip_lock_;
};

}  // namespace

void ShowSpaceEditor(BrowserWindowInterface* browser,
                     const Space& space,
                     base::OnceCallback<void(const Space&)> accepted) {
  const bool is_new = space.id.empty();
  BrowserView* const browser_view =
      BrowserView::GetBrowserViewForBrowser(browser);
  TabStripRegionView* const tab_strip = browser_view->tab_strip_view();

  auto editor_ptr = std::make_unique<SpaceEditor>(
      space, std::move(accepted),
      tab_strip ? tab_strip->GetExpandOnHoverLock(
                      ExpandOnHoverLockType::kKeepCurrentState)
                : nullptr);
  SpaceEditor* const editor = editor_ptr.get();

  auto picker = std::make_unique<IconPicker>(
      space.icon, base::BindRepeating(&SpaceEditor::OnIconSelected,
                                      base::Unretained(editor)));
  views::View* const picker_view = picker.get();

  ui::DialogModel::Builder builder(std::move(editor_ptr));
  builder.SetInternalName("PunkuSpaceEditor")
      .SetTitle(l10n_util::GetStringUTF16(is_new ? IDS_PUNKU_SPACES_NEW_TITLE
                                                 : IDS_PUNKU_SPACES_EDIT_TITLE))
      .AddTextfield(kNameField,
                    l10n_util::GetStringUTF16(IDS_PUNKU_SPACES_NAME_LABEL),
                    space.name)
      .AddCustomField(
          std::make_unique<views::BubbleDialogModelHost::CustomView>(
              std::move(picker),
              views::BubbleDialogModelHost::FieldType::kControl, picker_view))
      .AddOkButton(
          base::BindOnce(&SpaceEditor::OnAccepted, base::Unretained(editor)),
          ui::DialogModel::Button::Params().SetLabel(l10n_util::GetStringUTF16(
              is_new ? IDS_PUNKU_SPACES_CREATE : IDS_PUNKU_SPACES_SAVE)))
      .AddCancelButton(base::DoNothing())
      .SetInitiallyFocusedField(kNameField);
  if (auto containers = SpaceContainerModel::MaybeCreate(
          browser->GetProfile(), space,
          browser_view->GetWidget()->GetCompositor()->device_scale_factor())) {
    builder.AddCombobox(
        kContainerField,
        l10n_util::GetStringUTF16(IDS_PUNKU_SPACES_CONTAINER_LABEL),
        std::move(containers));
  }

  // The spaces may not be shown, like in full screen.
  views::View* const spaces =
      BrowserElementsViews::From(browser)->GetView(kSpacesElementId,
                                                   /*require_visible=*/true);
  auto bubble = std::make_unique<views::BubbleDialogModelHost>(
      builder.Build(), spaces ? spaces : browser_view->top_container(),
      views::BubbleBorder::TOP_LEFT);
  views::BubbleDialogDelegate::CreateBubbleDeprecated(
      std::move(bubble), views::Widget::InitParams::NATIVE_WIDGET_OWNS_WIDGET)
      ->Show();
}

}  // namespace punku
