// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef SRC_INFO_SERVER_NETWORK_CONTROL_FREEBSD_WIFI_H_
#define SRC_INFO_SERVER_NETWORK_CONTROL_FREEBSD_WIFI_H_

#include <QByteArray>
#include <QList>
#include <QString>
#include <QVariantList>

namespace panel::backend {

struct WifiAccessPoint {
  QByteArray ssid;
  QString address;
  QByteArray flags;
  int strength;
};

struct FreeBsdWifiSnapshot {
  QVariantList devices;
  QString selected;
  QList<WifiAccessPoint> access_points;
  WifiAccessPoint current{{}, {}, {}, -1};
  bool control_available = false;
  bool connected = false;
};

enum class WifiConnectionResult {
  Connecting,
  PasswordRequired,
  Failed,
};

FreeBsdWifiSnapshot ReadFreeBsdWifi(const QString& selected, bool scan);
WifiConnectionResult ConnectFreeBsdWifi(const QString& device,
    const WifiAccessPoint& access_point, const QString& password);
bool DisconnectFreeBsdWifi(const QString& device);

}  // namespace panel::backend

#endif  // SRC_INFO_SERVER_NETWORK_CONTROL_FREEBSD_WIFI_H_
