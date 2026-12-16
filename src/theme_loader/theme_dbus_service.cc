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

#include <QDBusConnection>
#include <QDBusError>
#include <QDBusMessage>
#include <QDBusMetaType>

#include "absl/log/log.h"
#include "absl/strings/str_cat.h"

#include "src/theme_loader/theme_dbus_service.h"
#include "src/utils/dbus_def.h"

namespace panel {
namespace loader {

ThemeDBusService::ThemeDBusService(QuickThemeProvider* theme, QObject* parent)
    : QObject(parent), theme_(theme) {
  qDBusRegisterMetaType<QMap<QString, QString>>();
  announced_ = GetProperties();

  QDBusConnection bus = QDBusConnection::sessionBus();
  if (!bus.registerObject(DBUS_PANEL_THEME_PATH, this,
      QDBusConnection::ExportScriptableSlots |
      QDBusConnection::ExportScriptableSignals |
      QDBusConnection::ExportAllProperties)) {
    LOG(ERROR) << absl::StrCat("Cannot register D-Bus object: ",
      bus.lastError().message().toStdString());
    return;
  }

  if (!bus.registerService(DBUS_PANEL_SERVICE)) {
    LOG(ERROR) << absl::StrCat("Cannot register D-Bus service: ",
      bus.lastError().message().toStdString());
    return;
  }

  connect(theme_, &QuickThemeProvider::ThemeChanged, this,
    &ThemeDBusService::OnThemeChanged);
  LOG(INFO) << absl::StrCat("Theme D-Bus service is up!!");
}

ThemeDBusService::~ThemeDBusService() {
  LOG(INFO) << absl::StrCat("ThemeDBusService is being deleted...");
}

QString ThemeDBusService::GetAccentColor() const {
  const QColor color = theme_->GetAccentColor();
  return color.isValid() ? color.name() : QString("");
}

QString ThemeDBusService::GetSchemeType() const {
  return utils::ColorPaletteWrapper::GetSchemeTypeId(theme_->GetSchemeType());
}

QString ThemeDBusService::GetSeed() const {
  return theme_->GetSeedColor().name();
}


/**
 * @brief Sets the color that all the others are generated from.
 *
 * @param color (const QString &) A color in #rrggbb format, a color name, or an
 *        empty string to follow flake-personalization-manager or the system.
 * @return void
 */

void ThemeDBusService::SetAccentColor(const QString& color) {
  const QString name = color.trimmed();
  if (!name.isEmpty() && !QColor::isValidColorName(name)) {
    sendErrorReply(QDBusError::InvalidArgs, QString("\"%1\" is not a color, "
      "use #rrggbb, a color name, or \"\" to follow the system.").arg(color));
    return;
  }

  if (!theme_->SetAccentColor(
      name.isEmpty() ? QColor() : QColor::fromString(name))) {
    sendErrorReply(QDBusError::Failed, "Cannot write the theme config file.");
  }
}


/**
 * @brief Sets how the colors are generated from the accent color.
 *
 * @param type (const QString &) One of @c ListSchemeTypes().
 * @return void
 */

void ThemeDBusService::SetSchemeType(const QString& type) {
  utils::ColorSchemeType parsed;
  if (!utils::ColorPaletteWrapper::ParseSchemeType(type, &parsed)) {
    sendErrorReply(QDBusError::InvalidArgs,
      QString("\"%1\" is not a scheme type, use one of: %2.")
        .arg(type, ListSchemeTypes().join(", ")));
    return;
  }

  if (!theme_->SetSchemeType(parsed)) {
    sendErrorReply(QDBusError::Failed, "Cannot write the theme config file.");
  }
}

void ThemeDBusService::Reset() {
  if (!theme_->ResetTheme()) {
    sendErrorReply(QDBusError::Failed, "Cannot write the theme config file.");
  }
}


/**
 * @brief Gets all the colors of the theme.
 *
 * @return (QMap<QString, QString>) The colors by their names in QML, in #rrggbb
 *         format, or #aarrggbb for the translucent ones.
 */

QMap<QString, QString> ThemeDBusService::GetColors() const {
  QMap<QString, QString> result;
  const QMap<QString, QColor> colors = theme_->GetColors();
  for (auto it = colors.cbegin(); it != colors.cend(); ++it) {
    result.insert(it.key(), it.value().name(
      it.value().alpha() == 255 ? QColor::HexRgb : QColor::HexArgb));
  }
  return result;
}

QStringList ThemeDBusService::ListSchemeTypes() const {
  return utils::ColorPaletteWrapper::GetSchemeTypeIds();
}

QVariantMap ThemeDBusService::GetProperties() const {
  return {
    {"AccentColor", GetAccentColor()},
    {"SchemeType", GetSchemeType()},
    {"Seed", GetSeed()},
  };
}

// Qt does not emit PropertiesChanged for exported properties on its own.
void ThemeDBusService::OnThemeChanged() {
  const QVariantMap current = GetProperties();
  QVariantMap changed;
  for (auto it = current.cbegin(); it != current.cend(); ++it) {
    if (announced_.value(it.key()) != it.value()) {
      changed.insert(it.key(), it.value());
    }
  }
  announced_ = current;

  if (!changed.isEmpty()) {
    QDBusMessage message = QDBusMessage::createSignal(DBUS_PANEL_THEME_PATH,
      DBUS_PROPERTIES_INTERFACE, DBUS_PROP_UPDTE_METHOD);
    message << DBUS_PANEL_THEME_INTERFACE << changed << QStringList();
    QDBusConnection::sessionBus().send(message);
  }
  emit Changed();
}

}  // namespace loader
}  // namespace panel
