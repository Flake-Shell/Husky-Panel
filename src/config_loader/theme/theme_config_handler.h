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

#ifndef SRC_CONFIG_LOADER_THEME_THEME_CONFIG_HANDLER_H_
#define SRC_CONFIG_LOADER_THEME_THEME_CONFIG_HANDLER_H_

#include <QColor>

#include "src/utils/color_palette_wrapper/color_palette_wrapper.h"

namespace panel {
namespace loader {

struct ThemeConfig {
  QColor accent_color;  // Invalid when following the system
  utils::ColorSchemeType scheme_type = utils::ColorSchemeType::kTonalSpot;
  // False when no scheme type was explicitly chosen, so the external
  // personalization manager can provide the variant.
  bool has_scheme_type = false;
};

class ThemeConfigHandler {
 public:
  static ThemeConfig GetThemeConfig();
  static bool SetThemeConfig(const ThemeConfig& config);
};

}  // namespace loader
}  // namespace panel

#endif  // SRC_CONFIG_LOADER_THEME_THEME_CONFIG_HANDLER_H_
