#include "motor_control_window.h"

#include <QApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>

int main(int argc, char **argv) {
  QApplication app(argc, argv);
  app.setApplicationName("ENCOS Motor Control");
  QQuickStyle::setStyle("Material");

  encos::MotorControlWindow backend;
  QQmlApplicationEngine engine;
  engine.rootContext()->setContextProperty("backend", &backend);
  engine.load(QUrl("qrc:/qml/main.qml"));
  if (engine.rootObjects().isEmpty())
    return 1;
  return app.exec();
}
