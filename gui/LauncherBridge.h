#pragma once

#include "nexus/NexusClient.h"
#include <QObject>
#include <QQmlEngine>
#include <QString>
#include <QVariantList>
#include <vector>

class LauncherBridge : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

  Q_PROPERTY(QVariantList profiles READ profiles NOTIFY profilesChanged)
  Q_PROPERTY(QVariantList versions READ versions NOTIFY versionsChanged)
  Q_PROPERTY(bool isBusy READ isBusy NOTIFY busyChanged)
  Q_PROPERTY(double progress READ progress NOTIFY progressChanged)
  Q_PROPERTY(QString statusText READ statusText NOTIFY statusTextChanged)

public:
  explicit LauncherBridge(QObject *parent = nullptr);

  QVariantList profiles() const { return profiles_model_; }
  QVariantList versions() const { return versions_model_; }
  bool isBusy() const { return is_busy_; }
  double progress() const { return progress_; }
  QString statusText() const { return status_text_; }

  Q_INVOKABLE void refreshVersions();
  Q_INVOKABLE bool isVersionInstalled(int versionIndex) const;
  Q_INVOKABLE void addProfile(const QString &username);
  Q_INVOKABLE void play(int profileIndex, int versionIndex);
  Q_INVOKABLE void openInstanceFolder(int versionIndex);

signals:
  void profilesChanged();
  void versionsChanged();
  void busyChanged();
  void progressChanged();
  void statusTextChanged();
  void errorOccurred(const QString &message);

private:
  void reloadProfilesModel();
  void setBusy(bool busy);

  nexus::NexusClient client_;
  std::vector<nexus::PlayerProfile> raw_profiles_;
  std::vector<nexus::VersionItem> raw_versions_;

  QVariantList profiles_model_;
  QVariantList versions_model_;
  bool is_busy_ = false;
  double progress_ = 0.0;
  QString status_text_;
};
