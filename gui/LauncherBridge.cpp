#include "LauncherBridge.h"
#include <QDesktopServices>
#include <QMetaObject>
#include <QStandardPaths>
#include <QUrl>
#include <QVariantMap>
#include <thread>

LauncherBridge::LauncherBridge(QObject *parent)
    : QObject(parent),
      client_(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
                  .toStdString()) {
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

  std::thread([this]() {
    try {
      auto fetched = client_.fetch_available_versions(false);
      QMetaObject::invokeMethod(this, [this, fetched = std::move(fetched)]() mutable {
        raw_versions_ = std::move(fetched);
        versions_model_.clear();
        for (const auto &v : raw_versions_) {
          QVariantMap item;
          item["name"] = QString::fromStdString(v.display_name);
          versions_model_.append(item);
        }
        emit versionsChanged();
        status_text_ = "";
        emit statusTextChanged();
        setBusy(false);
      });
    } catch (const std::exception &e) {
      QString err = QString::fromStdString(e.what());
      QMetaObject::invokeMethod(this, [this, err]() {
        status_text_ = "Error: " + err;
        emit statusTextChanged();
        emit errorOccurred(err);
        setBusy(false);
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

  std::thread([this, profile, version]() {
    try {
      nexus::LaunchSettings settings;
      settings.max_ram_mb = 4096;

      client_.install_and_launch(
          version, profile, settings,
          [this](size_t current, size_t total, const std::string &status) {
            double ratio = (total > 0) ? static_cast<double>(current) / total : 0.0;
            QString qstatus = QString::fromStdString(status);
            QMetaObject::invokeMethod(this, [this, ratio, qstatus]() {
              progress_ = ratio;
              status_text_ = qstatus;
              emit progressChanged();
              emit statusTextChanged();
            });
          });

      QMetaObject::invokeMethod(this, [this]() {
        emit versionsChanged();
        status_text_ = "";
        emit statusTextChanged();
        setBusy(false);
      });
    } catch (const std::exception &e) {
      QString err = QString::fromStdString(e.what());
      QMetaObject::invokeMethod(this, [this, err]() {
        status_text_ = "Launch error: " + err;
        emit statusTextChanged();
        emit errorOccurred(err);
        setBusy(false);
      });
    }
  }).detach();
}

void LauncherBridge::openInstanceFolder(int versionIndex) {
  if (versionIndex < 0 || static_cast<size_t>(versionIndex) >= raw_versions_.size()) return;
  auto path = client_.get_instance_dir(raw_versions_[versionIndex].id);
  QDesktopServices::openUrl(QUrl::fromLocalFile(QString::fromStdString(path.string())));
}

