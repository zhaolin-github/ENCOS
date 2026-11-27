#include "motor_control_window.h"

int main(int argc, char **argv) {
  QApplication app(argc, argv);
  encos::MotorControlWindow window;
  window.show();
  return app.exec();
}
