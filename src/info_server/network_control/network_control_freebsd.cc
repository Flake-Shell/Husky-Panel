// SPDX-License-Identifier: GPL-3.0-or-later
#include "src/info_server/network_control/network_control.h"

#if defined(__FreeBSD__)
#include <QMap>
#include <QThread>
#include <QTimer>

#include <algorithm>
#include <utility>

#include "src/info_server/network_control/freebsd_wifi.h"

namespace panel::backend {
namespace {

QString SecurityLabel(const QByteArray& flags) {
  if (flags.contains("SAE")) return QStringLiteral("WPA3 Personal");
  if (flags.contains("EAP")) return QStringLiteral("WPA/WPA2 Enterprise");
  if (flags.contains("OWE")) return QStringLiteral("OWE");
  if (flags.contains("WPA") || flags.contains("RSN")) {
    return QStringLiteral("WPA/WPA2 Personal");
  }
  if (flags.contains("WEP")) return QStringLiteral("WEP");
  return QStringLiteral("None");
}

}  // namespace

void NetworkControl::InitializeFreeBsdWifi() {
  wifi_thread_ = new QThread(this);
  wifi_worker_ = new QObject;
  wifi_worker_->moveToThread(wifi_thread_);
  connect(wifi_thread_, &QThread::finished, wifi_worker_, &QObject::deleteLater);
  wifi_thread_->start();

  auto* timer = new QTimer(this);
  connect(timer, &QTimer::timeout, this, &NetworkControl::RefreshFreeBsdWifi);
  timer->start(4000);
  RefreshFreeBsdWifi();
}

void NetworkControl::RefreshFreeBsdWifi() {
  if (wifi_refresh_pending_) return;
  wifi_refresh_pending_ = true;
  const auto selected = selected_wlan_device_path_;
  const bool scan = !last_wifi_scan_.isValid() || last_wifi_scan_.elapsed() >= 30000;
  if (scan) last_wifi_scan_.start();

  QMetaObject::invokeMethod(wifi_worker_, [this, selected, scan] {
    auto snapshot = ReadFreeBsdWifi(selected, scan);
    QMetaObject::invokeMethod(this, [this, selected, snapshot = std::move(snapshot)] {
      wifi_refresh_pending_ = false;
      if (selected_wlan_device_path_ != selected) {
        RefreshFreeBsdWifi();
        return;
      }
      ApplyFreeBsdWifi(snapshot);
    }, Qt::QueuedConnection);
  }, Qt::QueuedConnection);
}

void NetworkControl::ApplyFreeBsdWifi(const FreeBsdWifiSnapshot& snapshot) {
  const auto old_devices = wlan_devices_;
  const auto old_current = current_wlan_network_;
  const auto old_available = available_wlan_networks_;
  const auto old_selected = selected_wlan_device_path_;
  const bool old_control_available = wifi_control_available_;
  const bool old_has_wlan = has_wlan_;

  wlan_devices_ = snapshot.devices;
  selected_wlan_device_path_ = snapshot.selected;
  has_wlan_ = !wlan_devices_.isEmpty();
  wifi_control_available_ = snapshot.control_available;
  current_wlan_network_.clear();
  available_wlan_networks_.clear();

  const auto network_entry = [this](const WifiAccessPoint& point,
      const QString& status) -> QVariantMap {
    return {{"ssid", QString::fromUtf8(point.ssid)},
      {"strength", point.strength},
      {"security", SecurityLabel(point.flags)},
      {"icon", point.strength < 0 ? QStringLiteral("wifi_find")
                                  : WlanIconFromStrength(point.strength)},
      {"status", status},
      {"apPath", point.address},
      {"devicePath", selected_wlan_device_path_},
      {"isHotspot", false}, {"isUsb", false}, {"isBluetooth", false}};
  };

  if (snapshot.connected) {
    current_wlan_network_ = network_entry(snapshot.current, QStringLiteral("connected"));
    // A BSSID may change while the same SSID is selected.
    const auto active = snapshot.current.ssid;
    if (snapshot.current.address == pending_connect_ap_path_ ||
        std::any_of(snapshot.access_points.cbegin(), snapshot.access_points.cend(),
          [this, &active](const auto& point) {
            return point.address == pending_connect_ap_path_ && point.ssid == active;
          })) pending_connect_ap_path_.clear();
  }

  QMap<QByteArray, WifiAccessPoint> best;
  for (const auto& point : snapshot.access_points) {
    if (snapshot.connected && point.ssid == snapshot.current.ssid) continue;
    const auto previous = best.constFind(point.ssid);
    if (previous == best.cend() || point.address == pending_connect_ap_path_ ||
        (previous->address != pending_connect_ap_path_ && point.strength > previous->strength)) {
      best.insert(point.ssid, point);
    }
  }
  auto sorted = best.values();
  std::sort(sorted.begin(), sorted.end(), [](const auto& lhs, const auto& rhs) {
    return lhs.strength > rhs.strength;
  });
  for (const auto& point : sorted) {
    QString status;
    if (point.address == pending_connect_ap_path_) status = QStringLiteral("connecting");
    if (point.address == failed_wifi_ap_) status = QStringLiteral("failed");
    auto entry = network_entry(point, status);
    // The selected BSSID is for the UI, not an SSID value passed to supplicant.
    entry.insert("rawSsid", point.ssid);
    entry.insert("flags", point.flags);
    available_wlan_networks_.append(entry);
  }

  if (old_has_wlan != has_wlan_ || old_current != current_wlan_network_) emit StatusChanged();
  if (old_devices != wlan_devices_ || old_current != current_wlan_network_ ||
      old_available != available_wlan_networks_ || old_selected != selected_wlan_device_path_ ||
      old_control_available != wifi_control_available_) emit WlanChanged();
}

void NetworkControl::ConnectWlan(const QString& ap_path, const QString& password) {
  if (!CanManageWlan() || !pending_connect_ap_path_.isEmpty()) return;
  const auto entry = std::find_if(available_wlan_networks_.cbegin(),
    available_wlan_networks_.cend(), [&ap_path](const auto& candidate) {
      return candidate.toMap().value("apPath") == ap_path;
    });
  if (entry == available_wlan_networks_.cend()) return;

  const auto values = entry->toMap();
  const WifiAccessPoint point{values.value("rawSsid").toByteArray(), ap_path,
    values.value("flags").toByteArray(), values.value("strength").toInt()};
  const auto device = selected_wlan_device_path_;
  pending_connect_ap_path_ = ap_path;
  failed_wifi_ap_.clear();

  QMetaObject::invokeMethod(wifi_worker_, [this, device, point, password] {
    const auto result = ConnectFreeBsdWifi(device, point, password);
    QMetaObject::invokeMethod(this, [this, device, point, result] {
      if (selected_wlan_device_path_ != device || pending_connect_ap_path_ != point.address)
        return;
      if (result == WifiConnectionResult::Connecting) {
        QTimer::singleShot(20000, this, [this, device, point] {
          if (selected_wlan_device_path_ == device && pending_connect_ap_path_ == point.address) {
            pending_connect_ap_path_.clear();
            failed_wifi_ap_ = point.address;
            RefreshFreeBsdWifi();
          }
        });
      } else {
        pending_connect_ap_path_.clear();
        if (result == WifiConnectionResult::PasswordRequired) {
          emit PasswordRequired(QString::fromUtf8(point.ssid), point.address,
            QStringLiteral(NC_SEC_WPA_PERSONAL));
        } else {
          failed_wifi_ap_ = point.address;
        }
      }
      RefreshFreeBsdWifi();
    }, Qt::QueuedConnection);
  }, Qt::QueuedConnection);
}

void NetworkControl::ConnectWlanAdvanced(const QString& ap_path, const QVariantMap&) {
  failed_wifi_ap_ = ap_path;
  RefreshFreeBsdWifi();
}

void NetworkControl::DisconnectWlan(const QString& device_path) {
  if (!CanManageWlan() || device_path != selected_wlan_device_path_) return;
  QMetaObject::invokeMethod(wifi_worker_, [this, device_path] {
    DisconnectFreeBsdWifi(device_path);
    QMetaObject::invokeMethod(this, [this] { RefreshFreeBsdWifi(); }, Qt::QueuedConnection);
  }, Qt::QueuedConnection);
}

}  // namespace panel::backend
#endif
