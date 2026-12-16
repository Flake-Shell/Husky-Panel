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

#include <QSettings>
#include <QString>

#include "absl/log/log.h"
#include "absl/strings/str_cat.h"

#include "src/config_loader/path_finder/path_finder.h"
#include "src/config_loader/theme/theme_config_handler.h"

namespace panel {
namespace loader {

/**
 * @brief Reads the theme configuration.
 *
 * @note Missing or invalid values are replaced with the default ones.
 * @return (ThemeConfig) The configuration.
 */

ThemeConfig ThemeConfigHandler::GetThemeConfig() {
  ThemeConfig result;
  QSettings settings(PathFinder::GetThemeConfigPath(), QSettings::IniFormat);

  const QString color = settings.value("Theme/accent_color").toString();
  if (QColor::isValidColorName(color)) {
    result.accent_color = QColor::fromString(color);
  } else if (!color.isEmpty()) {
    LOG(WARNING) << absl::StrCat("Ignored the invalid accent color \"",
      color.toStdString(), "\" in the theme config file.");
  }

  const QString type = settings.value("Theme/scheme_type").toString();
  if (!type.isEmpty()) {
    if (utils::ColorPaletteWrapper::ParseSchemeType(
        type, &result.scheme_type)) {
      result.has_scheme_type = true;
    } else {
      LOG(WARNING) << absl::StrCat("Ignored the invalid scheme type \"",
        type.toStdString(), "\" in the theme config file.");
    }
  }

  return result;
}


/**
 * @brief Writes the theme configuration.
 *
 * @param config (const ThemeConfig &) The configuration.
 * @return (bool) True if it was written, false otherwise.
 */

bool ThemeConfigHandler::SetThemeConfig(const ThemeConfig& config) {
  QSettings settings(PathFinder::GetThemeConfigPath(), QSettings::IniFormat);
  settings.setValue("Theme/accent_color",
    config.accent_color.isValid() ? config.accent_color.name() : QString(""));
  if (config.has_scheme_type) {
    settings.setValue("Theme/scheme_type",
      utils::ColorPaletteWrapper::GetSchemeTypeId(config.scheme_type));
  } else {
    settings.remove("Theme/scheme_type");
  }
  settings.sync();

  if (settings.status() != QSettings::NoError) {
    LOG(ERROR) << absl::StrCat("Failed to write the theme config file!!");
    return false;
  }
  return true;
}

}  // namespace loader
}  // namespace panel
