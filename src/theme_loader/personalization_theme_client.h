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

#ifndef SRC_THEME_LOADER_PERSONALIZATION_THEME_CLIENT_H_
#define SRC_THEME_LOADER_PERSONALIZATION_THEME_CLIENT_H_

#include <QColor>
#include <QDBusConnection>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantMap>

#include "src/theme_loader/quick_theme_provider.h"
#include "src/utils/color_palette_wrapper/color_palette_wrapper.h"

namespace panel {
namespace loader {

/**
 * @brief Follows the seed color and scheme variant of Flake Personalization
 *        Manager over D-Bus.
 *
 * @details The service is optional. All D-Bus calls are asynchronous, so a
 *          missing or slow service never blocks the panel. When the service
 *          is unavailable, the theme provider keeps the system highlight
 *          color and its local configuration.
 * @see flake-personalization-manager's org.flake.PersonalizationManager
 */

class PersonalizationThemeClient : public QObject {
  Q_OBJECT

 public:
  explicit PersonalizationThemeClient(QuickThemeProvider* theme,
    QObject* parent = nullptr);
  ~PersonalizationThemeClient();

  /**
   * @brief Asks the personalization manager to recompute the seed color from
   *        a wallpaper image.
   *
   * @details Fire and forget. The new seed arrives later through the
   *          @c SeedChanged signal, and the colors are refreshed then.
   * @param image_path (const QString &) Path to the wallpaper image.
   * @return void
   */

  void RequestSeedRecalculation(const QString& image_path);

 private slots:
  void OnSeedChanged(const QString& seed_color);
  void OnVariantChanged(const QString& variant);
  void OnPropertiesChanged(const QString& interface,
    const QVariantMap& changed, const QStringList& invalidated);

 private:
  QuickThemeProvider* theme_ = nullptr;
  QDBusConnection bus_;
  QColor seed_color_;
  bool has_seed_color_ = false;
  utils::ColorSchemeType scheme_type_ = utils::ColorSchemeType::kTonalSpot;
  bool has_scheme_type_ = false;

  void FetchInitialTheme();
  void ApplyCachedTheme();
  bool UpdateSeedColor(const QString& raw);
  bool UpdateSchemeType(const QString& raw);
};

}  // namespace loader
}  // namespace panel

#endif  // SRC_THEME_LOADER_PERSONALIZATION_THEME_CLIENT_H_
