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

#ifndef SRC_THEME_LOADER_THEME_DBUS_SERVICE_H_
#define SRC_THEME_LOADER_THEME_DBUS_SERVICE_H_

#include <QColor>
#include <QDBusContext>
#include <QMap>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantMap>

#include "src/theme_loader/quick_theme_provider.h"
#include "src/utils/color_palette_wrapper/color_palette_wrapper.h"

namespace panel {
namespace loader {

/**
 * @brief Lets other programs read and change the colors of the panel via D-Bus.
 *
 * @note The members are named as those of Flake Top Panel, so that scripts work
 *       with both of them.
 * @see docs/dbus/D-Bus.md
 */

class ThemeDBusService : public QObject, protected QDBusContext {
  Q_OBJECT
  Q_CLASSINFO("D-Bus Interface", "cc.charofstring.HuskyPanel.Theme")

  Q_PROPERTY(QString AccentColor READ GetAccentColor)
  Q_PROPERTY(QString SchemeType READ GetSchemeType)
  Q_PROPERTY(QString Seed READ GetSeed)

 public:
  explicit ThemeDBusService(QuickThemeProvider* theme,
    QObject* parent = nullptr);
  ~ThemeDBusService();

  QString GetAccentColor() const;
  QString GetSchemeType() const;
  QString GetSeed() const;

 public slots:
  Q_SCRIPTABLE void SetAccentColor(const QString& color);
  Q_SCRIPTABLE void SetSchemeType(const QString& type);
  Q_SCRIPTABLE void Reset();
  Q_SCRIPTABLE QMap<QString, QString> GetColors() const;
  Q_SCRIPTABLE QStringList ListSchemeTypes() const;

 signals:
  Q_SCRIPTABLE void Changed();

 private:
  QuickThemeProvider* theme_ = nullptr;
  QVariantMap announced_;

  void Apply(const QColor& accent_color, utils::ColorSchemeType type);
  QVariantMap GetProperties() const;
  void OnThemeChanged();
};

}  // namespace loader
}  // namespace panel

#endif  // SRC_THEME_LOADER_THEME_DBUS_SERVICE_H_
