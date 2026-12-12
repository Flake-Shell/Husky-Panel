/*
 * Copyright (C) 2026 MarcusPy827
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#include <memory>

#include <QEasingCurve>

#include "absl/log/log.h"
#include "absl/log/check.h"
#include "absl/strings/str_format.h"
#include "absl/strings/str_cat.h"

#include "src/config_loader/theme/theme_config_handler.h"
#include "src/theme_loader/quick_theme_provider.h"
#include "src/utils/color_palette_wrapper/color_palette_wrapper.h"
#include "src/utils/colors/colors.h"

namespace panel {
namespace loader {

namespace {

constexpr int kTransitionDuration = 600;

QColor MixColors(const QColor& from, const QColor& to, qreal progress) {
  const auto mix = [progress](float a, float b) {
    return static_cast<float>(a + (b - a) * progress);
  };
  return QColor::fromRgbF(mix(from.redF(), to.redF()),
    mix(from.greenF(), to.greenF()), mix(from.blueF(), to.blueF()),
    mix(from.alphaF(), to.alphaF()));
}

}  // namespace

// All colors by their names in QML. One that is missing here does not change
// smoothly, and is not listed over D-Bus.
const QuickThemeProvider::ColorEntry QuickThemeProvider::kColors[] = {
  {"status_bar_bg", &QuickThemeProvider::status_bar_bg_},
  {"status_bar_primary", &QuickThemeProvider::status_bar_primary_},
  {"status_bar_surface_fg", &QuickThemeProvider::status_bar_surface_fg_},
  {"status_bar_state_layer_hover", &QuickThemeProvider::status_bar_state_layer_hover_},
  {"status_bar_state_layer_pressed", &QuickThemeProvider::status_bar_state_layer_pressed_},
  {"primary", &QuickThemeProvider::primary_},
  {"surface_container", &QuickThemeProvider::surface_container_},
  {"surface_fg", &QuickThemeProvider::surface_fg_},
  {"state_layer_hover", &QuickThemeProvider::state_layer_hover_},
  {"state_layer_pressed", &QuickThemeProvider::state_layer_pressed_},
  {"surface_bg", &QuickThemeProvider::surface_bg_},
  {"surface_container_low", &QuickThemeProvider::surface_container_low_},
  {"surface_variant_fg", &QuickThemeProvider::surface_variant_fg_},
  {"primary_container", &QuickThemeProvider::primary_container_},
  {"secondary_container", &QuickThemeProvider::secondary_container_},
  {"secondary_container_fg", &QuickThemeProvider::secondary_container_fg_},
  {"surface_container_lowest", &QuickThemeProvider::surface_container_lowest_},
  {"surface_container_high", &QuickThemeProvider::surface_container_high_},
  {"error", &QuickThemeProvider::error_},
  {"error_container", &QuickThemeProvider::error_container_},
  {"on_error_container", &QuickThemeProvider::on_error_container_},
  {"secondary", &QuickThemeProvider::secondary_},
};

QuickThemeProvider::QuickThemeProvider(QObject* parent) : QObject(parent) {
  LOG(INFO) << absl::StrCat("QuickThemeProvider constructer invoked!!");
  const ThemeConfig config = ThemeConfigHandler::GetThemeConfig();
  accent_color_ = config.accent_color;
  scheme_type_ = config.scheme_type;

  transition_.setStartValue(0.0);
  transition_.setEndValue(1.0);
  transition_.setDuration(kTransitionDuration);
  transition_.setEasingCurve(QEasingCurve::InOutCubic);
  connect(&transition_, &QVariantAnimation::valueChanged, this,
    [this](const QVariant& value) { ShowTransition(value.toReal()); });
  connect(&transition_, &QVariantAnimation::finished, this,
    [this]() { SetTransitioning(false); });

  RefreshTheme();
}

QuickThemeProvider::~QuickThemeProvider() {
  LOG(INFO) << absl::StrCat("QuickThemeProvider destructor invoked!!");
}

/**
 * @brief Generates the colors again, and changes to them smoothly.
 *
 * @note A transition that is still running is continued from the colors that
 *       are visible at the moment.
 * @return void
 */

void QuickThemeProvider::RefreshTheme() {
  transition_.stop();
  const bool is_first = transition_to_.isEmpty();
  transition_from_ = GetCurrentColors();

  LOG(INFO) << absl::StrCat("Now refreshing palette for QML...");
  seed_color_ = accent_color_.isValid() ? accent_color_ :
    utils::ColorPaletteWrapper::GetSystemHighlightColor();
  QString seed_color = seed_color_.name();
  bool is_dark = utils::ColorPaletteWrapper::IsDark();

  std::unique_ptr<material_color_utilities::DynamicScheme> scheme_gen =
    utils::ColorPaletteWrapper::GenScheme(
      seed_color, scheme_type_, is_dark);

  if (!is_dark) {
    std::unique_ptr<material_color_utilities::DynamicScheme> temp_dark_scheme =
      utils::ColorPaletteWrapper::GenScheme(
        seed_color, scheme_type_, true);
    if (WriteSchemeForStatusBar(*temp_dark_scheme) == 0) {
      WriteScheme(*scheme_gen);
    }
  } else {
    if (WriteSchemeForStatusBar(*scheme_gen) == 0) {
      WriteScheme(*scheme_gen);
    }
  }
  transition_to_ = GetCurrentColors();

  if (is_first) {
    emit SchemeUpdated();
  } else {
    SetTransitioning(true);
    ShowTransition(0.0);
    transition_.start();
  }
  emit ThemeChanged();
}

QList<QColor> QuickThemeProvider::GetCurrentColors() const {
  QList<QColor> result;
  for (const ColorEntry& entry : kColors) {
    result.append(this->*entry.color);
  }
  return result;
}

void QuickThemeProvider::ShowTransition(qreal progress) {
  qsizetype i = 0;
  for (const ColorEntry& entry : kColors) {
    this->*entry.color =
      MixColors(transition_from_[i], transition_to_[i], progress);
    ++i;
  }
  emit SchemeUpdated();
}


void QuickThemeProvider::SetTransitioning(bool is_transitioning) {
  if (is_transitioning_ != is_transitioning) {
    is_transitioning_ = is_transitioning;
    emit TransitioningChanged();
  }
}

bool QuickThemeProvider::IsTransitioning() const {
  return is_transitioning_;
}


/**
 * @brief Gets the colors of the theme, regardless of a running transition.
 *
 * @return (QMap<QString, QColor>) The colors by their names in QML.
 */

QMap<QString, QColor> QuickThemeProvider::GetColors() const {
  QMap<QString, QColor> result;
  qsizetype i = 0;
  for (const ColorEntry& entry : kColors) {
    result.insert(entry.name, transition_to_[i++]);
  }
  return result;
}

/**
 * @brief Changes the colors of the panel, and saves the choice.
 *
 * @param accent_color (const QColor &) The color to generate all the others
 *        from. An invalid one follows the highlight color of the system.
 * @param type (utils::ColorSchemeType) How to generate them.
 * @return (bool) False if it could not be saved. Nothing is changed then.
 */

bool QuickThemeProvider::SetTheme(const QColor& accent_color,
    utils::ColorSchemeType type) {
  if (!ThemeConfigHandler::SetThemeConfig({accent_color, type})) {
    return false;
  }

  accent_color_ = accent_color;
  scheme_type_ = type;
  RefreshTheme();
  return true;
}

QColor QuickThemeProvider::GetAccentColor() const {
  return accent_color_;
}

QColor QuickThemeProvider::GetSeedColor() const {
  return seed_color_;
}

utils::ColorSchemeType QuickThemeProvider::GetSchemeType() const {
  return scheme_type_;
}

void QuickThemeProvider::WriteScheme(const
    material_color_utilities::DynamicScheme & scheme) {
  primary_ = QColor(utils::ColorPaletteWrapper::Argb2Hex(
    scheme.GetPrimary()));
  surface_container_ = QColor(utils::ColorPaletteWrapper::Argb2Hex(
    scheme.GetSurfaceContainer()));
  surface_fg_ = QColor(utils::ColorPaletteWrapper::Argb2Hex(
    scheme.GetOnSurface()));

  QColor state_layer_base = QColor(utils::ColorPaletteWrapper::Argb2Hex(
    scheme.GetOnSurfaceVariant()));
  state_layer_hover_ = state_layer_base;
  state_layer_hover_.setAlphaF(0.08f);
  state_layer_pressed_ = state_layer_base;
  state_layer_pressed_.setAlphaF(0.10f);

  surface_bg_ = QColor(utils::ColorPaletteWrapper::Argb2Hex(
    scheme.GetSurface()));
  surface_container_low_ = QColor(utils::ColorPaletteWrapper::Argb2Hex(
    scheme.GetSurfaceContainerLow()));
  surface_container_lowest_ = QColor(utils::ColorPaletteWrapper::Argb2Hex(
    scheme.GetSurfaceContainerLowest()));
  surface_container_high_ = QColor(utils::ColorPaletteWrapper::Argb2Hex(
    scheme.GetSurfaceContainerHigh()));
  surface_variant_fg_ = QColor(utils::ColorPaletteWrapper::Argb2Hex(
    scheme.GetOnSurfaceVariant()));
  primary_container_ = QColor(utils::ColorPaletteWrapper::Argb2Hex(
    scheme.GetPrimaryContainer()));
  secondary_container_ = QColor(utils::ColorPaletteWrapper::Argb2Hex(
    scheme.GetSecondaryContainer()));
  secondary_container_fg_ = QColor(
    utils::ColorPaletteWrapper::Argb2Hex(
      scheme.GetOnSecondaryContainer()));
  error_ = QColor(utils::ColorPaletteWrapper::Argb2Hex(
    scheme.GetError()));
  error_container_ = QColor(utils::ColorPaletteWrapper::Argb2Hex(
    scheme.GetErrorContainer()));
  on_error_container_ = QColor(utils::ColorPaletteWrapper::Argb2Hex(
    scheme.GetOnErrorContainer()));
  secondary_ = QColor(utils::ColorPaletteWrapper::Argb2Hex(
    scheme.GetSecondary()));
}

int QuickThemeProvider::WriteSchemeForStatusBar(const
    material_color_utilities::DynamicScheme & scheme) {
  status_bar_bg_ = QColor(utils::ColorPaletteWrapper::Argb2Hex(
    scheme.GetSurfaceContainer()));
  status_bar_primary_ = QColor(utils::ColorPaletteWrapper::Argb2Hex(
    scheme.GetPrimary()));
  status_bar_surface_fg_ = QColor(utils::ColorPaletteWrapper::Argb2Hex(
    scheme.GetOnSurface()));
  QColor state_layer_base = QColor(utils::ColorPaletteWrapper::Argb2Hex(
    scheme.GetOnSurfaceVariant()));
  status_bar_state_layer_hover_ = state_layer_base;
  status_bar_state_layer_hover_.setAlphaF(0.08f);
  status_bar_state_layer_pressed_ = state_layer_base;
  status_bar_state_layer_pressed_.setAlphaF(0.10f);
  return 0;
}

const QColor QuickThemeProvider::GetStatusBarBg() {
  return status_bar_bg_;
}

const QColor QuickThemeProvider::GetStatusBarPrimary() {
  return status_bar_primary_;
}

const QColor QuickThemeProvider::GetStatusBarSurfaceFg() {
  return status_bar_surface_fg_;
}

const QColor QuickThemeProvider::GetStatusBarStateLayerHover() {
  return status_bar_state_layer_hover_;
}

const QColor QuickThemeProvider::GetStatusBarStateLayerPressed() {
  return status_bar_state_layer_pressed_;
}

const QColor QuickThemeProvider::GetPrimary() {
  return primary_;
}

const QColor QuickThemeProvider::GetSurfaceContainer() {
  return surface_container_;
}

const QColor QuickThemeProvider::GetSurfaceFg() {
  return surface_fg_;
}

const QColor QuickThemeProvider::GetStateLayerHover() {
  return state_layer_hover_;
}

const QColor QuickThemeProvider::GetStateLayerPressed() {
  return state_layer_pressed_;
}

const QColor QuickThemeProvider::GetSurfaceBg() {
  return surface_bg_;
}

const QColor QuickThemeProvider::GetSurfaceContainerLow() {
  return surface_container_low_;
}

const QColor QuickThemeProvider::GetSurfaceContainerLowest() {
  return surface_container_lowest_;
}

const QColor QuickThemeProvider::GetSurfaceContainerHigh() {
  return surface_container_high_;
}

const QColor QuickThemeProvider::GetSurfaceVariantFg() {
  return surface_variant_fg_;
}

const QColor QuickThemeProvider::GetPrimaryContainer() {
  return primary_container_;
}

const QColor QuickThemeProvider::GetSecondaryContainer() {
  return secondary_container_;
}

const QColor QuickThemeProvider::GetSecondaryContainerFg() {
  return secondary_container_fg_;
}

const QColor QuickThemeProvider::GetError() {
  return error_;
}

const QColor QuickThemeProvider::GetErrorContainer() {
  return error_container_;
}

const QColor QuickThemeProvider::GetOnErrorContainer() {
  return on_error_container_;
}

const QColor QuickThemeProvider::GetSecondary() {
  return secondary_;
}

}  // namespace loader
}  // namespace panel
