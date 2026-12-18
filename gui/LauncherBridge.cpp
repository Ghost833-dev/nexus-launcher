#include "LauncherBridge.h"
#include <QDesktopServices>
#include <QMetaObject>
#include <QPointer>
#include <QStandardPaths>
#include <QUrl>
#include <QVariantMap>
#include <filesystem>
#include <thread>

namespace {

std::filesystem::path qstringToFsPath(const QString &qstr) {
  QByteArray utf8 = qstr.toUtf8();
  return std::filesystem::path(
      reinterpret_cast<const char8_t *>(utf8.constBegin()),
      reinterpret_cast<const char8_t *>(utf8.constEnd()));
}

QString fsPathToQString(const std::filesystem::path &path) {
  auto u8 = path.u8string();
  return QString::fromUtf8(reinterpret_cast<const char *>(u8.data()),
                           static_cast<qsizetype>(u8.size()));
}

} // namespace

LauncherBridge::LauncherBridge(QObject *parent)
    : QObject(parent),
      client_(qstringToFsPath(
          QStandardPaths::writableLocation(QStandardPaths::AppDataLocation))) {
  reloadProfilesModel();
  refreshVersions();
}

void LauncherBridge::reloadProfilesModel() {
  raw_profiles_ = client_.get_profiles();
  profiles_model_.clear();
  for (const auto &p : raw_profiles_) {
    QVariantMap item;
    item["name"] = QString::fromStdString(p.username);
    profiles_model_.append(item);
  }
  emit profilesChanged();
}

void LauncherBridge::setBusy(bool busy) {
  if (is_busy_ != busy) {
    is_busy_ = busy;
    emit busyChanged();
  }
}

void LauncherBridge::refreshVersions() {
  if (is_busy_) return;
  setBusy(true);
  status_text_ = "Fetching versions...";
  emit statusTextChanged();

  QPointer<LauncherBridge> self(this);

  std::thread([self]() {
    if (!self) return;
    try {
      auto fetched = self->client_.fetch_available_versions(false);
      QMetaObject::invokeMethod(self, [self, fetched = std::move(fetched)]() mutable {
        if (!self) return;
        self->raw_versions_ = std::move(fetched);
        self->versions_model_.clear();
        for (const auto &v : self->raw_versions_) {
          QVariantMap item;
          item["name"] = QString::fromStdString(v.display_name);
          item["installed"] = v.is_installed;
          self->versions_model_.append(item);
        }
        emit self->versionsChanged();
        self->status_text_ = "";
        emit self->statusTextChanged();
        self->setBusy(false);
      });
    } catch (const std::exception &e) {
      QString err = QString::fromStdString(e.what());
      QMetaObject::invokeMethod(self, [self, err]() {
        if (!self) return;
        self->status_text_ = "Error: " + err;
        emit self->statusTextChanged();
        emit self->errorOccurred(err);
        self->setBusy(false);
      });
    }
  }).detach();
}

bool LauncherBridge::isVersionInstalled(int versionIndex) const {
  if (versionIndex < 0 || static_cast<size_t>(versionIndex) >= raw_versions_.size()) {
    return false;
  }
  return client_.is_version_installed(raw_versions_[versionIndex].id);
}

void LauncherBridge::addProfile(const QString &username) {
  if (username.trimmed().isEmpty()) return;
  client_.add_profile(username.trimmed().toStdString());
  reloadProfilesModel();
}

void LauncherBridge::play(int profileIndex, int versionIndex) {
  if (is_busy_) return;
  if (profileIndex < 0 || static_cast<size_t>(profileIndex) >= raw_profiles_.size()) return;
  if (versionIndex < 0 || static_cast<size_t>(versionIndex) >= raw_versions_.size()) return;

  const auto profile = raw_profiles_[profileIndex];
  const auto version = raw_versions_[versionIndex];

  setBusy(true);
  progress_ = 0.0;
  emit progressChanged();

  QPointer<LauncherBridge> self(this);

  std::thread([self, profile, version, versionIndex]() {
    if (!self) return;
    try {
      nexus::LaunchSettings settings;
      settings.max_ram_mb = 4096;

      self->client_.install_and_launch(
          version, profile, settings,
          [self](size_t current, size_t total, const std::string &status) {
            if (!self) return;
            double ratio = (total > 0) ? static_cast<double>(current) / total : 0.0;
            QString qstatus = QString::fromStdString(status);
            QMetaObject::invokeMethod(self, [self, ratio, qstatus]() {
              if (!self) return;
              self->progress_ = ratio;
              self->status_text_ = qstatus;
              emit self->progressChanged();
              emit self->statusTextChanged();
            });
          });

      QMetaObject::invokeMethod(self, [self, versionIndex]() {
        if (!self) return;
        if (versionIndex >= 0 && static_cast<size_t>(versionIndex) < self->raw_versions_.size()) {
          self->raw_versions_[versionIndex].is_installed = true;
          QVariantMap item = self->versions_model_[versionIndex].toMap();
          item["installed"] = true;
          self->versions_model_[versionIndex] = item;
        }
        emit self->versionsChanged();
        self->status_text_ = "";
        emit self->statusTextChanged();
        self->setBusy(false);
      });
    } catch (const std::exception &e) {
      QString err = QString::fromStdString(e.what());
      QMetaObject::invokeMethod(self, [self, err]() {
        if (!self) return;
        self->status_text_ = "Launch error: " + err;
        emit self->statusTextChanged();
        emit self->errorOccurred(err);
        self->setBusy(false);
      });
    }
  }).detach();
}

void LauncherBridge::openInstanceFolder(int versionIndex) {
  if (versionIndex < 0 || static_cast<size_t>(versionIndex) >= raw_versions_.size()) return;
  auto path = client_.get_instance_dir(raw_versions_[versionIndex].id);
  QDesktopServices::openUrl(QUrl::fromLocalFile(fsPathToQString(path)));
}
