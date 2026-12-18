#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QString>

#ifdef _WIN32
#include <windows.h>
void winMessageHandler(QtMsgType type, const QMessageLogContext &,
                       const QString &msg) {
  if (type == QtCriticalMsg || type == QtFatalMsg) {
    MessageBoxW(nullptr, reinterpret_cast<LPCWSTR>(msg.utf16()),
                L"NexusLauncher Error", MB_OK | MB_ICONERROR);
  }
}
#endif

int main(int argc, char *argv[]) {
#ifdef _WIN32
  qInstallMessageHandler(winMessageHandler);
#endif
  QGuiApplication app(argc, argv);
  QCoreApplication::setApplicationName("NexusLauncher");

  QQmlApplicationEngine engine;
  QObject::connect(
      &engine, &QQmlApplicationEngine::objectCreationFailed, &app,
      []() { QCoreApplication::exit(-1); }, Qt::QueuedConnection);
  engine.loadFromModule("NexusUI", "Main");

  return app.exec();
}
