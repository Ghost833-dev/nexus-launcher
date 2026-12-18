#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QSGRendererInterface>
#include <cstdio>
#include <exception>

#ifdef _WIN32
#include <windows.h>
#endif

static FILE *g_log_file = nullptr;

void write_log(const char *msg) {
  if (!g_log_file) {
    g_log_file = std::fopen("nexus_debug.log", "w");
  }
  if (g_log_file) {
    std::fprintf(g_log_file, "%s\n", msg);
    std::fflush(g_log_file);
  }
  std::fprintf(stderr, "%s\n", msg);
  std::fflush(stderr);
}

void qt_log_handler(QtMsgType, const QMessageLogContext &, const QString &msg) {
  write_log(msg.toUtf8().constData());
}

int main(int argc, char *argv[]) {
  write_log("[1] Entered main()");
  qInstallMessageHandler(qt_log_handler);

  try {
#ifdef _WIN32
    QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL);
    write_log("[2] Set GraphicsApi to OpenGL");
#endif

    QGuiApplication app(argc, argv);
    QCoreApplication::setApplicationName("NexusLauncher");
    write_log("[3] QGuiApplication created");

    QQmlApplicationEngine engine;
    write_log("[4] QQmlApplicationEngine created");

    QObject::connect(
        &engine, &QQmlApplicationEngine::objectCreationFailed,
        &app, []() {
          write_log("[ERROR] QML objectCreationFailed!");
          QCoreApplication::exit(-1);
        },
        Qt::QueuedConnection);

    write_log("[5] Loading NexusUI Main...");
    engine.loadFromModule("NexusUI", "Main");
    write_log("[6] Entering app.exec()");

    return app.exec();
  } catch (const std::exception &e) {
    write_log("[EXCEPTION] Caught std::exception:");
    write_log(e.what());
    return 1;
  } catch (...) {
    write_log("[EXCEPTION] Caught unknown exception!");
    return 1;
  }
}
