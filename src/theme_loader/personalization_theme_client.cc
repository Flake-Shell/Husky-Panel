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

#include <QDBusMessage>
#include <QDBusPendingCall>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>

#include "absl/log/log.h"
#include "absl/strings/str_cat.h"

#include "src/theme_loader/personalization_theme_client.h"
#include "src/utils/dbus_def.h"

namespace panel {
namespace loader {

namespace {

constexpr int kInitialCallTimeoutMs = 30000;
constexpr int kRequestTimeoutMs = 30000;

}  // namespace

PersonalizationThemeClient::PersonalizationThemeClient(
    QuickThemeProvider* theme, QObject* parent)
    : QObject(parent), theme_(theme),
      bus_(QDBusConnection::sessionBus()) {
  if (theme_ == nullptr) {
    LOG(ERROR) << absl::StrCat("PersonalizationThemeClient needs a theme ",
      "provider.");
    return;
  }

  // Subscribe before fetching, so a change that happens while the initial
  // request is in flight is not lost.
  const bool seed_subscribed = bus_.connect(
    DBUS_PERSONALIZATION_MANAGER_SERVICE,
    DBUS_PERSONALIZATION_MANAGER_PATH,
    DBUS_PERSONALIZATION_MANAGER_INTERFACE,
    QStringLiteral(DBUS_PERSONALIZATION_MANAGER_SEED_CHANGED_SIGNAL),
    this, SLOT(OnSeedChanged(QString)));
  const bool variant_subscribed = bus_.connect(
    DBUS_PERSONALIZATION_MANAGER_SERVICE,
    DBUS_PERSONALIZATION_MANAGER_PATH,
    DBUS_PERSONALIZATION_MANAGER_INTERFACE,
    QStringLiteral(DBUS_PERSONALIZATION_MANAGER_VARIANT_CHANGED_SIGNAL),
    this, SLOT(OnVariantChanged(QString)));
  const bool properties_subscribed = bus_.connect(
    DBUS_PERSONALIZATION_MANAGER_SERVICE,
    DBUS_PERSONALIZATION_MANAGER_PATH,
    DBUS_PROPERTIES_INTERFACE,
    QStringLiteral(DBUS_PROP_UPDTE_METHOD),
    this,
    SLOT(OnPropertiesChanged(QString, QVariantMap, QStringList)));
  if (!seed_subscribed || !variant_subscribed || !properties_subscribed) {
    LOG(WARNING) << absl::StrCat("Failed to subscribe to the D-Bus signals ",
      "of flake-personalization-manager.");
  }

  FetchInitialTheme();
}

PersonalizationThemeClient::~PersonalizationThemeClient() {
  LOG(INFO) << absl::StrCat("PersonalizationThemeClient is being deleted...");
}

/**
 * @brief Fetches the seed color and variant asynchronously.
 *
 * @details Uses @c org.freedesktop.DBus.Properties.GetAll, which also starts
 *          the activatable service if it is installed. A missing service only
 *          produces an asynchronous error; nothing waits for it.
 * @return void
 */

void PersonalizationThemeClient::FetchInitialTheme() {
  if (!bus_.isConnected()) {
    LOG(INFO) << absl::StrCat("No session bus, skipping the theme request to ",
      "flake-personalization-manager.");
    return;
  }

  QDBusMessage call = QDBusMessage::createMethodCall(
    DBUS_PERSONALIZATION_MANAGER_SERVICE,
    DBUS_PERSONALIZATION_MANAGER_PATH,
    DBUS_PROPERTIES_INTERFACE,
    QStringLiteral("GetAll"));
  call << QString(DBUS_PERSONALIZATION_MANAGER_INTERFACE);

  auto* watcher = new QDBusPendingCallWatcher(
    bus_.asyncCall(call, kInitialCallTimeoutMs), this);
  connect(watcher, &QDBusPendingCallWatcher::finished, this,
    [this](QDBusPendingCallWatcher* watcher) {
      const QDBusPendingReply<QVariantMap> reply = *watcher;
      watcher->deleteLater();
      if (reply.isError()) {
        LOG(INFO) << absl::StrCat("flake-personalization-manager is not ",
          "available, keeping the original theme source: ",
          reply.error().message().toStdString(), ".");
        return;
      }

      const QVariantMap properties = reply.value();
      bool updated = false;
      if (properties.contains(
          QStringLiteral(DBUS_PERSONALIZATION_MANAGER_SEED_PROPERTY))) {
        updated |= UpdateSeedColor(properties.value(
          QStringLiteral(DBUS_PERSONALIZATION_MANAGER_SEED_PROPERTY))
          .toString());
      }
      if (properties.contains(
          QStringLiteral(DBUS_PERSONALIZATION_MANAGER_VARIANT_PROPERTY))) {
        updated |= UpdateSchemeType(properties.value(
          QStringLiteral(DBUS_PERSONALIZATION_MANAGER_VARIANT_PROPERTY))
          .toString());
      }
      if (updated) {
        ApplyCachedTheme();
      }
    });
}

void PersonalizationThemeClient::OnSeedChanged(const QString& seed_color) {
  if (UpdateSeedColor(seed_color)) {
    ApplyCachedTheme();
  }
}

void PersonalizationThemeClient::OnVariantChanged(const QString& variant) {
  if (UpdateSchemeType(variant)) {
    ApplyCachedTheme();
  }
}

void PersonalizationThemeClient::OnPropertiesChanged(
    const QString& interface, const QVariantMap& changed,
    const QStringList& invalidated) {
  if (interface != DBUS_PERSONALIZATION_MANAGER_INTERFACE) {
    return;
  }

  bool updated = false;
  if (changed.contains(
      QStringLiteral(DBUS_PERSONALIZATION_MANAGER_SEED_PROPERTY))) {
    updated |= UpdateSeedColor(changed.value(
      QStringLiteral(DBUS_PERSONALIZATION_MANAGER_SEED_PROPERTY)).toString());
  }
  if (changed.contains(
      QStringLiteral(DBUS_PERSONALIZATION_MANAGER_VARIANT_PROPERTY))) {
    updated |= UpdateSchemeType(changed.value(
      QStringLiteral(DBUS_PERSONALIZATION_MANAGER_VARIANT_PROPERTY))
      .toString());
  }
  if (updated) {
    ApplyCachedTheme();
  }

  if (invalidated.contains(
        QStringLiteral(DBUS_PERSONALIZATION_MANAGER_SEED_PROPERTY)) ||
      invalidated.contains(
        QStringLiteral(DBUS_PERSONALIZATION_MANAGER_VARIANT_PROPERTY))) {
    FetchInitialTheme();
  }
}

/**
 * @brief Updates the cached seed color from a value received over D-Bus.
 *
 * @param raw (const QString &) A color such as @c #RRGGBB, or empty to clear.
 * @return (bool) True if the cached value changed.
 */

bool PersonalizationThemeClient::UpdateSeedColor(const QString& raw) {
  const QString text = raw.trimmed();
  if (text.isEmpty()) {
    if (!has_seed_color_) {
      return false;
    }
    has_seed_color_ = false;
    seed_color_ = QColor();
    return true;
  }

  if (!QColor::isValidColorName(text)) {
    LOG(WARNING) << absl::StrCat("Ignored the invalid seed color \"",
      text.toStdString(), "\" from flake-personalization-manager.");
    return false;
  }

  const QColor parsed = QColor::fromString(text);
  if (!parsed.isValid()) {
    LOG(WARNING) << absl::StrCat("Ignored the invalid seed color \"",
      text.toStdString(), "\" from flake-personalization-manager.");
    return false;
  }
  if (has_seed_color_ && parsed.rgba() == seed_color_.rgba()) {
    return false;
  }

  seed_color_ = parsed;
  has_seed_color_ = true;
  return true;
}

/**
 * @brief Updates the cached scheme variant from a value received over D-Bus.
 *
 * @param raw (const QString &) A variant name such as @c tonal-spot.
 * @return (bool) True if the cached value changed.
 */

bool PersonalizationThemeClient::UpdateSchemeType(const QString& raw) {
  const QString text = raw.trimmed();
  if (text.isEmpty()) {
    if (!has_scheme_type_) {
      return false;
    }
    has_scheme_type_ = false;
    return true;
  }

  utils::ColorSchemeType parsed;
  if (!utils::ColorPaletteWrapper::ParseSchemeType(text, &parsed)) {
    LOG(WARNING) << absl::StrCat("Ignored the invalid scheme variant \"",
      text.toStdString(), "\" from flake-personalization-manager.");
    return false;
  }
  if (has_scheme_type_ && parsed == scheme_type_) {
    return false;
  }

  scheme_type_ = parsed;
  has_scheme_type_ = true;
  return true;
}

void PersonalizationThemeClient::ApplyCachedTheme() {
  if (theme_ == nullptr) {
    return;
  }
  theme_->SetPersonalizationTheme(
    has_seed_color_ ? seed_color_ : QColor(),
    scheme_type_, has_scheme_type_);
}

/**
 * @brief Asks the personalization manager to recompute the seed color from
 *        a wallpaper image.
 *
 * @param image_path (const QString &) Path to the wallpaper image.
 * @return void
 */

void PersonalizationThemeClient::RequestSeedRecalculation(
    const QString& image_path) {
  const QString path = image_path.trimmed();
  if (path.isEmpty() || !bus_.isConnected()) {
    return;
  }

  QDBusMessage call = QDBusMessage::createMethodCall(
    DBUS_PERSONALIZATION_MANAGER_SERVICE,
    DBUS_PERSONALIZATION_MANAGER_PATH,
    DBUS_PERSONALIZATION_MANAGER_INTERFACE,
    QStringLiteral(DBUS_PERSONALIZATION_MANAGER_SET_WALLPAPER_METHOD));
  call << path;
  bus_.asyncCall(call, kRequestTimeoutMs);
}

}  // namespace loader
}  // namespace panel
