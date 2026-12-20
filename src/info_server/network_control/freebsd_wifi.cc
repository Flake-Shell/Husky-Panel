// SPDX-License-Identifier: GPL-3.0-or-later
#include "src/info_server/network_control/freebsd_wifi.h"

#if defined(__FreeBSD__)
#include <sys/socket.h>
#include <sys/un.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <net/if_dl.h>
#include <net/if_types.h>
#include <poll.h>
#include <unistd.h>

#include <QDir>
#include <QMap>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QVariantMap>

#include <algorithm>
#include <cstring>
#include <memory>

namespace panel::backend {
namespace {

constexpr char kControlDir[] = "/var/run/wpa_supplicant";
constexpr int kResponseTimeoutMs = 1000;

class Supplicant {
 public:
  explicit Supplicant(const QString& device) {
    if (!QRegularExpression(QStringLiteral("^[a-zA-Z][a-zA-Z0-9_.-]*$"))
        .match(device).hasMatch() || !directory_.isValid()) {
      return;
    }

    sockaddr_un local{};
    sockaddr_un remote{};
    const QByteArray local_path = directory_.filePath("control").toLocal8Bit();
    const QByteArray remote_path =
      QDir(kControlDir).filePath(device).toLocal8Bit();
    if (local_path.size() >= static_cast<qsizetype>(sizeof(local.sun_path)) ||
        remote_path.size() >= static_cast<qsizetype>(sizeof(remote.sun_path))) {
      return;
    }

    socket_ = socket(AF_UNIX, SOCK_DGRAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
    if (socket_ < 0) return;
    local.sun_family = AF_UNIX;
    remote.sun_family = AF_UNIX;
    std::memcpy(local.sun_path, local_path.constData(), local_path.size() + 1);
    std::memcpy(remote.sun_path, remote_path.constData(), remote_path.size() + 1);
    if (bind(socket_, reinterpret_cast<const sockaddr*>(&local),
          sizeof(local)) != 0 ||
        connect(socket_, reinterpret_cast<const sockaddr*>(&remote),
          sizeof(remote)) != 0) {
      close(socket_);
      socket_ = -1;
    }
  }

  ~Supplicant() {
    if (socket_ >= 0) close(socket_);
  }

  Supplicant(const Supplicant&) = delete;
  Supplicant& operator=(const Supplicant&) = delete;

  QByteArray Request(const QByteArray& command) {
    if (socket_ < 0 ||
        send(socket_, command.constData(), command.size(), 0) != command.size()) {
      return {};
    }
    pollfd descriptor{socket_, POLLIN, 0};
    if (poll(&descriptor, 1, kResponseTimeoutMs) != 1 ||
        !(descriptor.revents & POLLIN)) {
      // A late reply belongs to this request. Discard the socket so it
      // cannot be mistaken for the response to the next request.
      close(socket_);
      socket_ = -1;
      return {};
    }
    QByteArray reply(65536, Qt::Uninitialized);
    const auto size = recv(socket_, reply.data(), reply.size(), 0);
    if (size <= 0 || size == reply.size()) return {};
    reply.resize(size);
    return reply;
  }

  bool Command(const QByteArray& command) {
    return Request(command).trimmed() == "OK";
  }

 private:
  QTemporaryDir directory_;
  int socket_{-1};
};

QByteArray DecodeSsid(const QByteArray& encoded) {
  QByteArray decoded;
  for (qsizetype i = 0; i < encoded.size(); ++i) {
    const char byte = encoded[i];
    if (byte != '\\' || i + 1 == encoded.size()) {
      decoded.append(byte);
      continue;
    }
    switch (encoded[++i]) {
      case 'n': decoded.append('\n'); break;
      case 'r': decoded.append('\r'); break;
      case 't': decoded.append('\t'); break;
      case 'e': decoded.append('\x1b'); break;
      case 'x': {
        bool valid = false;
        const int hex = encoded.mid(i + 1, 2).toInt(&valid, 16);
        if (valid && i + 2 < encoded.size()) {
          decoded.append(static_cast<char>(hex));
          i += 2;
        }
        break;
      }
      default: decoded.append(encoded[i]); break;
    }
  }
  return decoded;
}

int SignalPercent(const QByteArray& signal) {
  bool valid = false;
  const int level = signal.toInt(&valid);
  if (!valid || level == 0) return -1;
  // Drivers report either dBm or a non-negative relative signal level.
  return level < 0 ? qBound(0, 2 * (100 + level), 100)
                   : qMin(level, 100);
}

QMap<QByteArray, QByteArray> Properties(const QByteArray& reply) {
  QMap<QByteArray, QByteArray> values;
  for (const auto& line : reply.split('\n')) {
    const auto end = line.indexOf('=');
    if (end > 0) values.insert(line.left(end), line.mid(end + 1));
  }
  return values;
}

QList<WifiAccessPoint> AccessPoints(const QByteArray& reply) {
  QList<WifiAccessPoint> points;
  const auto rows = reply.split('\n');
  for (qsizetype i = 1; i < rows.size(); ++i) {
    const auto fields = rows[i].split('\t');
    if (fields.size() != 5 || fields[4].isEmpty()) continue;
    points.append({DecodeSsid(fields[4]), QString::fromLatin1(fields[0]),
      fields[3], SignalPercent(fields[2])});
  }
  return points;
}

QMap<QString, bool> WirelessInterfaces() {
  QMap<QString, bool> result;
  ifaddrs* addresses = nullptr;
  if (getifaddrs(&addresses) != 0) return result;
  const std::unique_ptr<ifaddrs, decltype(&freeifaddrs)> list(
    addresses, freeifaddrs);
  for (const auto* address = list.get(); address; address = address->ifa_next) {
    if (!address->ifa_addr || address->ifa_addr->sa_family != AF_LINK) continue;
    const auto* link = reinterpret_cast<const sockaddr_dl*>(address->ifa_addr);
    if (link->sdl_type == IFT_IEEE80211) {
      result.insert(QString::fromLocal8Bit(address->ifa_name),
        address->ifa_flags & IFF_UP);
    }
  }
  // Drivers can expose a managed interface with a generic Ethernet link type.
  for (const auto& name : QDir(kControlDir).entryList(QDir::System)) {
    const QByteArray interface = name.toLocal8Bit();
    if (if_nametoindex(interface.constData()) && !result.contains(name)) {
      for (const auto* address = list.get(); address; address = address->ifa_next) {
        if (interface == address->ifa_name) {
          result.insert(name, address->ifa_flags & IFF_UP);
          break;
        }
      }
    }
  }
  return result;
}

}  // namespace

FreeBsdWifiSnapshot ReadFreeBsdWifi(const QString& selected, bool scan) {
  FreeBsdWifiSnapshot snapshot;
  const auto interfaces = WirelessInterfaces();
  if (interfaces.isEmpty()) return snapshot;

  snapshot.selected = interfaces.contains(selected) ? selected : interfaces.firstKey();
  if (selected.isEmpty()) {
    for (auto it = interfaces.cbegin(); it != interfaces.cend(); ++it) {
      if (it.value()) {
        snapshot.selected = it.key();
        break;
      }
    }
  }
  for (auto it = interfaces.cbegin(); it != interfaces.cend(); ++it) {
    snapshot.devices.append(QVariantMap{{"name", it.key()}, {"path", it.key()},
        {"enabled", it.value()}});
  }
  if (!interfaces.value(snapshot.selected)) return snapshot;

  Supplicant supplicant(snapshot.selected);
  const auto status = Properties(supplicant.Request("STATUS"));
  snapshot.control_available = status.contains("wpa_state");
  if (!snapshot.control_available) return snapshot;

  if (scan || selected != snapshot.selected) supplicant.Request("SCAN");
  snapshot.access_points = AccessPoints(supplicant.Request("SCAN_RESULTS"));
  snapshot.connected = status.value("wpa_state") == "COMPLETED";
  if (!snapshot.connected) return snapshot;

  const auto address = QString::fromLatin1(status.value("bssid"));
  snapshot.current = {DecodeSsid(status.value("ssid")), address, {},
    SignalPercent(Properties(supplicant.Request("SIGNAL_POLL")).value("RSSI"))};
  for (const auto& point : snapshot.access_points) {
    if (point.address == address) {
      snapshot.current.flags = point.flags;
      if (snapshot.current.strength < 0) snapshot.current.strength = point.strength;
      break;
    }
  }
  if (snapshot.current.flags.isEmpty() && status.value("key_mgmt") != "NONE") {
    snapshot.current.flags = status.value("key_mgmt");
  }
  return snapshot;
}

WifiConnectionResult ConnectFreeBsdWifi(const QString& device,
    const WifiAccessPoint& access_point, const QString& password) {
  using Result = WifiConnectionResult;
  Supplicant supplicant(device);
  const QByteArray networks = supplicant.Request("LIST_NETWORKS");
  if (networks.isEmpty() || networks.startsWith("FAIL")) return Result::Failed;

  const bool personal = access_point.flags.contains("PSK");
  const bool sae = !personal && access_point.flags.contains("SAE");
  const bool secured = personal || sae;
  if (sae && !supplicant.Request("GET_CAPABILITY key_mgmt")
      .simplified().split(' ').contains("SAE")) return Result::Failed;
  const bool open = access_point.flags.contains("[ESS]") &&
    !access_point.flags.contains("WPA") && !access_point.flags.contains("RSN") &&
    !access_point.flags.contains("WEP") && !access_point.flags.contains("OWE") &&
    !access_point.flags.contains("DPP") && !access_point.flags.contains("WAPI") &&
    !access_point.flags.contains("PRIVACY");
  const auto rows = networks.split('\n');
  for (qsizetype i = 1; i < rows.size(); ++i) {
    const auto fields = rows[i].split('\t');
    if (fields.size() < 4 || fields[3].contains("[P2P-PERSISTENT]") ||
        DecodeSsid(fields[1]) != access_point.ssid) continue;
    bool valid = false;
    const int id = fields[0].toInt(&valid);
    if (!valid || id < 0) continue;
    // An explicitly provided password means the user is creating a new
    // in-memory profile. Keep the saved credentials intact.
    if (!password.isEmpty()) continue;
    const auto number = QByteArray::number(id);
    const auto modes = supplicant.Request("GET_NETWORK " + number + " key_mgmt")
      .simplified().split(' ');
    const bool matching_security = (open && modes.contains("NONE")) ||
      (personal && (modes.contains("WPA-PSK") || modes.contains("FT-PSK") ||
        modes.contains("WPA-PSK-SHA256"))) ||
      (sae && (modes.contains("SAE") || modes.contains("FT-SAE"))) ||
      (access_point.flags.contains("EAP") && (modes.contains("WPA-EAP") ||
        modes.contains("WPA-EAP-SHA256") || modes.contains("FT-EAP")));
    if (matching_security) {
      return supplicant.Command("SELECT_NETWORK " + number)
        ? Result::Connecting : Result::Failed;
    }
  }

  if ((!secured && !open) || access_point.ssid.isEmpty() ||
      access_point.ssid.size() > 32) return Result::Failed;
  if (secured && password.isEmpty()) return Result::PasswordRequired;

  const auto pass = password.toUtf8();
  const bool hex_psk = personal && pass.size() == 64
    && QByteArray::fromHex(pass).toHex() == pass.toLower();
  const bool control_chars = std::any_of(pass.cbegin(), pass.cend(),
    [](unsigned char byte) { return byte < 32 || byte == 127; });
  if (secured && !hex_psk &&
      ((personal && pass.size() < 8) || pass.size() > 63 || control_chars)) {
    return Result::Failed;
  }

  bool valid = false;
  const int id = supplicant.Request("ADD_NETWORK").trimmed().toInt(&valid);
  if (!valid || id < 0) return Result::Failed;
  const auto number = QByteArray::number(id);
  const auto set = "SET_NETWORK " + number + " ";
  const QByteArray key_mgmt = personal ? "WPA-PSK" : sae ? "SAE" : "NONE";
  const QByteArray quoted_password = '"' + pass + '"';
  if (!supplicant.Command(set + "ssid " + access_point.ssid.toHex()) ||
      !supplicant.Command(set + "key_mgmt " + key_mgmt) ||
      (personal && !supplicant.Command(set + "psk " +
          (hex_psk ? pass : quoted_password))) ||
      (sae && (!supplicant.Command(set + "ieee80211w 2") ||
          !supplicant.Command(set + "sae_password " + quoted_password))) ||
      !supplicant.Command("SELECT_NETWORK " + number)) {
    supplicant.Command("REMOVE_NETWORK " + number);
    return Result::Failed;
  }
  return Result::Connecting;
}

bool DisconnectFreeBsdWifi(const QString& device) {
  return Supplicant(device).Command("DISCONNECT");
}

}  // namespace panel::backend
#endif
