#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSGRendererInterface>

int main(int argc, char *argv[]) {
#ifdef _WIN32
  QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL);
#endif

  QGuiApplication app(argc, argv);
  QCoreApplication::setApplicationName("NexusLauncher");
  QQuickStyle::setStyle("Basic");

  QQmlApplicationEngine engine;
  QObject::connect(
      &engine, &QQmlApplicationEngine::objectCreationFailed,
      &app, []() { QCoreApplication::exit(-1); },
      Qt::QueuedConnection);
  engine.loadFromModule("NexusUI", "Main");

  return app.exec();
}
