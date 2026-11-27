#include "motor_control_window.h"

namespace encos {

MotorControlWindow::MotorControlWindow(QWidget *parent)
    : QMainWindow(parent), frameTimer_(new QTimer(this)),
      feedbackTimer_(new QTimer(this)), autoSendTimer_(new QTimer(this)),
      networkCheckTimer_(new QTimer(this)), calibrationTimer_(new QTimer(this)),
      jsonTimer_(new QTimer(this)), jsonDeadlineTimer_(new QTimer(this)),
      jsonBlinkTimer_(new QTimer(this)), telemetryTimer_(new QTimer(this)),
      telemetryBlinkTimer_(new QTimer(this)), udpSocket_(new QUdpSocket(this)),
      jsonSocket_(new QUdpSocket(this)), telemetrySocket_(new QUdpSocket(this)),
      telemetryReceiveSocket_(new QUdpSocket(this)),
      tcpSocket_(new QTcpSocket(this)), canSocket_(-1) {
  setWindowTitle("Robot Motor Control Dashboard");
  resize(1200, 760);
  setWindowFlags(windowFlags() | Qt::WindowMaximizeButtonHint);
  initializeMotors();
  buildUi();
  connect(frameTimer_, &QTimer::timeout, this,
          &MotorControlWindow::onFrameRefreshTick);
  connect(frameTimer_, &QTimer::timeout, this,
          &MotorControlWindow::updateTelemetryChart);
  connect(feedbackTimer_, &QTimer::timeout, this,
          &MotorControlWindow::onFeedbackRefreshTick);
  connect(autoSendTimer_, &QTimer::timeout, this,
          &MotorControlWindow::onAutoSendTick);
  connect(networkCheckTimer_, &QTimer::timeout, this,
          &MotorControlWindow::onNetworkCheck);
  calibrationTimer_->setSingleShot(true);
  connect(calibrationTimer_, &QTimer::timeout, this,
          &MotorControlWindow::onCalibrationTimeout);
  connect(udpSocket_, &QUdpSocket::readyRead, this,
          &MotorControlWindow::onUdpReadyRead);
  connect(telemetryReceiveSocket_, &QUdpSocket::readyRead, this,
          &MotorControlWindow::onTelemetryReadyRead);
  connect(jsonTimer_, &QTimer::timeout, this,
          &MotorControlWindow::sendJsonDatagram);
  connect(telemetryTimer_, &QTimer::timeout, this,
          &MotorControlWindow::sendTelemetryDatagram);
  jsonDeadlineTimer_->setSingleShot(true);
  connect(jsonDeadlineTimer_, &QTimer::timeout, this,
          &MotorControlWindow::stopJsonBroadcast);
  connect(jsonBlinkTimer_, &QTimer::timeout, this, [this]() {
    jsonBlinkOn_ = !jsonBlinkOn_;
    jsonSendButton_->setStyleSheet(
        jsonBlinkOn_ ? "background-color: #32b85a; color: white;"
                     : "background-color: #ffc344; color: black;");
  });
  connect(telemetryBlinkTimer_, &QTimer::timeout, this, [this]() {
    telemetryBlinkOn_ = !telemetryBlinkOn_;
    telemetrySendButton_->setStyleSheet(
        telemetryBlinkOn_ ? "background-color: #32b85a; color: white;"
                          : "background-color: #ffc344; color: black;");
  });
  connect(tcpSocket_, &QTcpSocket::readyRead, this,
          &MotorControlWindow::onTcpReadyRead);
  frameTimer_->start(500);
  feedbackTimer_->start(1000);
  networkCheckTimer_->start(1000);
  odometryClock_.start();
  refreshLocalAddressInfo();
  updateFramePreview();
  updateFeedbackTable();
}

void MotorControlWindow::onSendClicked() { sendCurrentFrame(); }

void MotorControlWindow::onStopSendingClicked() {
  autoSendTimer_->stop();
  calibrationResumeAutoSend_ = false;
}

void MotorControlWindow::onSelectAllClicked() {
  for (int i = 0; i < motorList_.size(); ++i) {
    motorList_[i].enabled = true;
    if (motorMatrix_ && motorMatrix_->cellWidget(i, 0)) {
      auto *cb = qobject_cast<QCheckBox *>(motorMatrix_->cellWidget(i, 0));
      if (cb) {
        cb->setChecked(true);
      }
    }
  }
  updateFramePreview();
}

void MotorControlWindow::onClearAllClicked() {
  for (int i = 0; i < motorList_.size(); ++i) {
    motorList_[i].enabled = false;
    if (motorMatrix_ && motorMatrix_->cellWidget(i, 0)) {
      auto *cb = qobject_cast<QCheckBox *>(motorMatrix_->cellWidget(i, 0));
      if (cb) {
        cb->setChecked(false);
      }
    }
    applyMotorRowVisualState(i, "idle");
  }
  updateFramePreview();
}

void MotorControlWindow::onSetDirectionClicked() {
  const std::array<int, 4> motorIds = {{8, 2, 6, 4}};
  const std::array<QDoubleSpinBox *, 4> positionEditors = {
      {positionCan8Edit_, positionCan2Edit_, positionCan6Edit_,
       positionCan4Edit_}};
  const double expectedSpeedRpm = positionSpeedEdit_->value();
  const double currentThresholdAmps = positionCurrentEdit_->value();

  for (size_t i = 0; i < motorIds.size(); ++i) {
    const int row = motorIds[i] - 1;
    MotorEntry &motor = motorList_[row];
    motor.enabled = true;

    if (auto *enableBox =
            qobject_cast<QCheckBox *>(motorMatrix_->cellWidget(row, 0))) {
      enableBox->setChecked(true);
    }
    if (auto *command =
            qobject_cast<QComboBox *>(motorMatrix_->cellWidget(row, 3))) {
      command->setCurrentText("pos");
    }

    motor.commandName = "pos";
    motor.rawData =
        encodePackedPosition(static_cast<float>(positionEditors[i]->value()),
                             expectedSpeedRpm, currentThresholdAmps);
    motor.rawDataLen = static_cast<int>(motor.rawData.size());
    motor.rawPayloadManual = true;
    refreshHexByteEditorsForRow(row);
  }

  updateFramePreview();
}

void MotorControlWindow::onSetSpeedClicked() {
  const std::array<int, 4> motorIds = {{7, 1, 5, 3}};
  const std::array<QDoubleSpinBox *, 4> speedEditors = {
      {speedCan7Edit_, speedCan1Edit_, speedCan5Edit_, speedCan3Edit_}};
  const double currentThresholdAmps = speedCurrentEdit_->value();

  for (size_t i = 0; i < motorIds.size(); ++i) {
    const int row = motorIds[i] - 1;
    MotorEntry &motor = motorList_[row];
    motor.enabled = true;
    if (auto *enableBox =
            qobject_cast<QCheckBox *>(motorMatrix_->cellWidget(row, 0))) {
      enableBox->setChecked(true);
    }
    if (auto *command =
            qobject_cast<QComboBox *>(motorMatrix_->cellWidget(row, 3))) {
      command->setCurrentText("spd");
    }

    motor.commandName = "spd";
    motor.rawData.fill(0);
    const auto payload = encodeSpeedCommand(
        static_cast<float>(speedEditors[i]->value()), currentThresholdAmps);
    std::copy(payload.begin(), payload.end(), motor.rawData.begin());
    motor.rawDataLen = static_cast<int>(payload.size());
    motor.rawPayloadManual = true;
    refreshHexByteEditorsForRow(row);
  }

  updateFramePreview();
}

void MotorControlWindow::onArrowUpClicked() {
  speedCan7Edit_->setValue(speedCan7Edit_->value() + 0.5);
  speedCan5Edit_->setValue(speedCan5Edit_->value() + 0.5);
  speedCan1Edit_->setValue(speedCan1Edit_->value() - 0.5);
  speedCan3Edit_->setValue(speedCan3Edit_->value() - 0.5);
  onSetSpeedClicked();
}

void MotorControlWindow::onArrowDownClicked() {
  speedCan7Edit_->setValue(speedCan7Edit_->value() - 0.5);
  speedCan5Edit_->setValue(speedCan5Edit_->value() - 0.5);
  speedCan1Edit_->setValue(speedCan1Edit_->value() + 0.5);
  speedCan3Edit_->setValue(speedCan3Edit_->value() + 0.5);
  onSetSpeedClicked();
}

void MotorControlWindow::onArrowLeftClicked() {
  positionCan8Edit_->setValue(positionCan8Edit_->value() - 0.5);
  positionCan2Edit_->setValue(positionCan2Edit_->value() - 0.5);
  positionCan6Edit_->setValue(positionCan6Edit_->value() + 0.5);
  positionCan4Edit_->setValue(positionCan4Edit_->value() + 0.5);
  onSetDirectionClicked();
}

void MotorControlWindow::onArrowRightClicked() {
  positionCan8Edit_->setValue(positionCan8Edit_->value() + 0.5);
  positionCan2Edit_->setValue(positionCan2Edit_->value() + 0.5);
  positionCan6Edit_->setValue(positionCan6Edit_->value() - 0.5);
  positionCan4Edit_->setValue(positionCan4Edit_->value() - 0.5);
  onSetDirectionClicked();
}

void MotorControlWindow::onCalibrationClicked() {
  if (!networkConnected_) {
    if (transportCombo_->currentData().toInt() ==
            static_cast<int>(TransportMode::CanSocketCan) &&
        !applySocketCanBitrate()) {
      QMessageBox::warning(this, "Calibration",
                           QString("Could not prepare SocketCAN interface %1.")
                               .arg(canInterfaceEdit_->text().trimmed()));
      return;
    }
    if (!probeNetwork()) {
      QMessageBox::warning(this, "Calibration",
                           "Could not connect the selected transport.");
      return;
    }
    networkConnected_ = true;
    setNetworkStatus(true, "CONNECTED");
    connectButton_->setChecked(true);
    connectButton_->setText("Disconnect Network");
  } else if (!probeNetwork()) {
    QMessageBox::warning(this, "Calibration",
                         "The selected transport is no longer connected.");
    return;
  }

  calibrationResumeAutoSend_ = autoSendTimer_->isActive();
  autoSendTimer_->stop();
  calibrationPending_.fill(true);
  calibrationActive_ = true;
  calibrationButton_->setEnabled(false);
  calibrationButton_->setText("Reading...");

  std::array<MotorPackMsg, 8> queries{};
  QByteArray payload;
  for (int motorId = 1; motorId <= 8; ++motorId) {
    MotorConfig config = motor_config_make(1, 0, static_cast<uint16_t>(motorId),
                                           MOTOR_MODEL_EC_A2806_P2);
    const MotorParameter parameter =
        ((motorId % 2) != 0) ? MOTOR_PARAM_SPEED : MOTOR_PARAM_POSITION;
    if (!motor_build_get_parameter(
            &config, parameter, &queries[static_cast<size_t>(motorId - 1)])) {
      finishCalibration(false, "Failed to build query frames.");
      return;
    }
    payload.append(reinterpret_cast<const char *>(
                       &queries[static_cast<size_t>(motorId - 1)]),
                   static_cast<int>(sizeof(MotorPackMsg)));
  }

  const int transport = transportCombo_->currentData().toInt();
  const QHostAddress udpHost(hostEdit_->text());
  const quint16 udpPort = static_cast<quint16>(portEdit_->value());
  const int delay = qRound(delayEdits_[0]->value() * 1000.0);
  if (delay > 0) {
    QTimer::singleShot(delay, this,
                       [this, payload, queries, transport, udpHost, udpPort]() {
                         sendCalibrationQueries(payload, queries, transport,
                                                udpHost, udpPort);
                       });
  } else {
    sendCalibrationQueries(payload, queries, transport, udpHost, udpPort);
  }
}

void MotorControlWindow::sendCalibrationQueries(
    const QByteArray &payload, const std::array<MotorPackMsg, 8> &queries,
    int transport, const QHostAddress &udpHost, quint16 udpPort) {
  if (!calibrationActive_) {
    return;
  }
  bool sent = false;
  if (transport == static_cast<int>(TransportMode::CanSocketCan)) {
    int sentCount = 0;
    sent = true;
    for (const MotorPackMsg &query : queries) {
      if (!sendCanFrame(query, sentCount)) {
        sent = false;
        break;
      }
    }
  } else if (transport == static_cast<int>(TransportMode::UdpCan)) {
    if (prepareMotorUdp()) {
      const qint64 count = udpSocket_->writeDatagram(
          payload, udpHost, udpPort);
      sent = count == payload.size();
    }
  } else {
    if (connectMotorTcp()) {
      const qint64 count = tcpSocket_->write(payload);
      sent = count == payload.size() && tcpSocket_->waitForBytesWritten(1000);
    }
  }

  if (!sent) {
    finishCalibration(false, "Failed to send the eight query frames.");
    return;
  }

  calibrationTimer_->start(1500 + feedbackDelayMs());
}

void MotorControlWindow::onCalibrationTimeout() {
  QStringList missing;
  for (size_t index = 0; index < calibrationPending_.size(); ++index) {
    if (calibrationPending_[index]) {
      missing << QString::number(index + 1);
    }
  }
  finishCalibration(
      false, QString("No query response from CAN %1.").arg(missing.join(", ")));
}

void MotorControlWindow::onStopClicked() {
  for (int row = 0; row < motorList_.size(); ++row) {
    MotorEntry &motor = motorList_[row];
    motor.enabled = true;
    if (auto *enableBox =
            qobject_cast<QCheckBox *>(motorMatrix_->cellWidget(row, 0))) {
      enableBox->setChecked(true);
    }
    if (auto *command =
            qobject_cast<QComboBox *>(motorMatrix_->cellWidget(row, 3))) {
      command->setCurrentText("stop");
    }

    motor.commandName = "stop";
    motor.rawData.fill(0);
    motor.rawData[0] = 0x69;
    motor.rawDataLen = 3;
    motor.rawPayloadManual = true;
    refreshHexByteEditorsForRow(row);
  }

  updateFramePreview();
}

void MotorControlWindow::onFrameRefreshTick() { updateFramePreview(); }

void MotorControlWindow::onFeedbackRefreshTick() {
  updateOdometry();
  updateFeedbackTable();
}

void MotorControlWindow::initializeMotors() {
  motorList_.clear();
  for (int i = 0; i < 8; ++i) {
    MotorEntry entry;
    entry.id = i + 1;
    entry.name = QString("Motor %1").arg(i + 1);
    entry.enabled = true;
    entry.model = MOTOR_MODEL_EC_A2806_P2;
    entry.commandName = ((entry.id % 2) != 0) ? "spd" : "pos";
    entry.param1 = 0.0;
    entry.param2 = 1.5;
    entry.param3 = ((entry.id % 2) != 0) ? kFeedbackType1 : 0.0;
    entry.param4 = ((entry.id % 2) == 0) ? kFeedbackType1 : 0.0;
    motorList_.append(entry);
  }
}

QJsonDocument MotorControlWindow::buildJsonCommand() const {
  QJsonArray fields;
  const auto add = [&fields](int id, const QString &name, const QString &unit,
                             const QString &value) {
    QJsonObject field;
    field.insert("id", id);
    field.insert("name", name);
    field.insert("remark", "");
    field.insert("unit", unit);
    field.insert("value", value);
    fields.append(field);
  };
  const auto number = [](double value) {
    return QString::number(value, 'f', 3);
  };
  const auto direction = [](double value) {
    if (std::fabs(value) < 0.0005) {
      return QString("stable");
    }
    return value > 0.0 ? QString("正转") : QString("反转");
  };
  add(1, "指令执行时长", "s", number(jsonDurationEdit_->value()));
  const std::array<int, 4> driveIds = {{7, 1, 5, 3}};
  const std::array<QString, 4> wheels = {
      {"左前轮", "右前轮", "左后轮", "右后轮"}};
  for (int i = 0; i < 4; ++i) {
    const MotorEntry &motor = motorList_[driveIds[i] - 1];
    const double speed = motor.enabled ? commandSpeed(motor) : 0.0;
    add(2 + i * 2, wheels[i] + "行进电机方向", "", direction(speed));
    add(3 + i * 2, wheels[i] + "行进电机速度", "°/s",
        number(rpm_to_degs(speed)));
  }
  const std::array<int, 4> steeringIds = {{8, 2, 6, 4}};
  for (int i = 0; i < 4; ++i) {
    const MotorEntry &motor = motorList_[steeringIds[i] - 1];
    const double angle = motor.enabled ? commandPosition(motor) : 0.0;
    const double speed = motor.enabled ? commandPositionSpeed(motor) : 0.0;
    add(10 + i * 4, wheels[i] + "转向电机方向", "", direction(angle));
    add(11 + i * 4, wheels[i] + "转向控制模式", "", "旋变控制");
    add(12 + i * 4, wheels[i] + "转向电机速度", "°/s",
        number(rpm_to_degs(speed)));
    add(13 + i * 4, wheels[i] + "转向电机目标角度", "°", number(angle));
  }
  return QJsonDocument(fields);
}

QJsonDocument MotorControlWindow::buildJsonTelemetry() const {
  QJsonArray fields;
  const std::array<int, 4> driveIds = {{7, 1, 5, 3}};
  const std::array<int, 4> steeringIds = {{8, 2, 6, 4}};
  const std::array<QString, 4> wheels = {
      {"左前轮", "右前轮", "左后轮", "右后轮"}};
  const auto telemetry = [&fields](const QString &id, const QString &name,
                                   const QString &measure,
                                   const QJsonValue &value,
                                   const QDateTime &receivedAt) {
    QJsonObject field;
    field.insert("iD", id);
    field.insert("measure", measure);
    field.insert("name", name);
    field.insert("receiverTime",
                 receivedAt.toString("yyyy-MM-dd hh:mm:ss.zzz"));
    field.insert("satelliteTime",
                 receivedAt.addSecs(-3).toString("yyyy-MM-dd hh:mm:ss.zzz"));
    field.insert("value", value);
    fields.append(field);
  };
  const QDateTime now = QDateTime::currentDateTime();
  // Local odometry is +X forward, +Y left. The initial compass bearing
  // aligns rover forward with the ENU frame at the odometry origin.
  const double bearingRad = deg_to_rad(initialBearingEdit_->value());
  const double east = odometryX_ * std::sin(bearingRad) -
                      odometryY_ * std::cos(bearingRad);
  const double north = odometryX_ * std::cos(bearingRad) +
                       odometryY_ * std::sin(bearingRad);
  const double yawEnuDeg = rad_to_deg(std::atan2(
      std::sin(M_PI / 2.0 - bearingRad + odometryHeading_),
      std::cos(M_PI / 2.0 - bearingRad + odometryHeading_)));
  const double headingNorthDeg =
      std::fmod(initialBearingEdit_->value() -
                        rad_to_deg(odometryHeading_) + 360.0,
                360.0);
  telemetry("TMK52-9", "车位置X(东)", "m", east, now);
  telemetry("TMK52-10", "车位置Y(北)", "m", north, now);
  const std::array<QString, 8> bodyNames = {
      {"车位置Z", "车纵向速度", "车横向速度", "车合速度", "车偏航角",
       "车俯仰角", "车滚转角", "车航向角"}};
  for (int i = 0; i < 8; ++i) {
    const double value = i == 4 ? yawEnuDeg
                               : (i == 7 ? headingNorthDeg : 0.0);
    telemetry(QString("TMK52-%1").arg(i + 11), bodyNames[i],
              i == 0 ? "m" : (i < 4 ? "m/s" : (i == 4 || i == 7 ? "°" : "rad")),
              value, now);
  }
  telemetry("TMK52-19", "行驶里程", "m", odometryDistance_, now);
  for (int i = 0; i < 4; ++i) {
    const MotorFeedbackState &drive = rawFeedbackStates_[driveIds[i] - 1];
    telemetry(QString("TMK54-%1").arg(i + 17), wheels[i] + "转速实测值", "°/s",
              freshFeedback(drive, now)
                  ? rads_to_deg_s(drive.decoded.speed_rad_s)
                  : 0.0,
              freshFeedback(drive, now) ? drive.receivedAt : now);
  }
  for (int i = 0; i < 4; ++i) {
    const MotorFeedbackState &steering = rawFeedbackStates_[steeringIds[i] - 1];
    telemetry(QString("TMK54-%1").arg(i + 21), wheels[i] + "转向实测值", "°",
              freshFeedback(steering, now)
                  ? rad_to_deg(steering.decoded.position_rad)
                  : 0.0,
              freshFeedback(steering, now) ? steering.receivedAt : now);
  }
  const auto &fl = rawFeedbackStates_[7];
  const auto &fr = rawFeedbackStates_[1];
  const auto &rl = rawFeedbackStates_[5];
  const auto &rr = rawFeedbackStates_[3];
  QString turn = "直行";
  if (freshFeedback(fl, now) && freshFeedback(fr, now) &&
      freshFeedback(rl, now) && freshFeedback(rr, now)) {
    constexpr float threshold = 0.01f;
    if (fl.decoded.position_rad > threshold &&
        fr.decoded.position_rad > threshold &&
        rl.decoded.position_rad < -threshold &&
        rr.decoded.position_rad < -threshold) {
      turn = "右转";
    } else if (fl.decoded.position_rad < -threshold &&
               fr.decoded.position_rad < -threshold &&
               rl.decoded.position_rad > threshold &&
               rr.decoded.position_rad > threshold) {
      turn = "左转";
    }
  }
  telemetry("TMK54-25", "当前转向模式", "", turn, now);
  return QJsonDocument(fields);
}

bool MotorControlWindow::freshFeedback(const MotorFeedbackState &state,
                                       const QDateTime &now) {
  return state.received && state.decoded.error == 0 &&
         state.receivedAt.msecsTo(now) >= 0 &&
         state.receivedAt.msecsTo(now) <= 2000;
}

void MotorControlWindow::updateOdometry() {
  const double dt = odometryClock_.restart() / 1000.0;
  const QDateTime now = QDateTime::currentDateTime();
  if (!odometryEnabled_ || calibrationActive_) {
    odometryReady_ = false;
    return;
  }
  if (dt <= 0.0 || dt > 1.5) {
    odometryReady_ = false;
    return;
  }
  constexpr std::array<int, 4> drives = {{7, 1, 5, 3}};
  constexpr std::array<int, 4> steers = {{8, 2, 6, 4}};
  constexpr std::array<double, 4> x = {{0.9125, 0.9125, -0.9125, -0.9125}};
  constexpr std::array<double, 4> y = {{0.6525, -0.6525, 0.6525, -0.6525}};
  // Type 1 speed feedback spans -18..18 rad/s in 12 bits. Zero maps to
  // -0.0044 rad/s after integer encoding, so ignore one quantization step.
  constexpr double kZeroSpeedDeadbandRadS = 36.0 / 4095.0;
  double vx = 0.0;
  double vy = 0.0;
  double yawNumerator = 0.0;
  double yawDenominator = 0.0;
  for (int i = 0; i < 4; ++i) {
    const auto &drive = feedbackStates_[drives[i] - 1];
    const auto &steer = feedbackStates_[steers[i] - 1];
    if (!freshFeedback(drive, now) || !freshFeedback(steer, now)) {
      odometryReady_ = false;
      return;
    }
    const double sign = (i == 1 || i == 3) ? -1.0 : 1.0;
    const double motorSpeed =
        std::fabs(drive.decoded.speed_rad_s) <= kZeroSpeedDeadbandRadS
            ? 0.0
            : drive.decoded.speed_rad_s;
    const double wheelSpeed = sign * 0.20 * motorSpeed;
    const double angle = -steer.decoded.position_rad;
    const double wheelVx = wheelSpeed * std::cos(angle);
    const double wheelVy = wheelSpeed * std::sin(angle);
    vx += wheelVx;
    vy += wheelVy;
    yawNumerator += -y[i] * wheelVx + x[i] * wheelVy;
    yawDenominator += x[i] * x[i] + y[i] * y[i];
  }
  vx /= 4.0;
  vy /= 4.0;
  if (!odometryReady_) {
    odometryReady_ = true;
    return;
  }
  const double yawRate = yawNumerator / yawDenominator;
  const double midHeading = odometryHeading_ + yawRate * dt / 2.0;
  odometryX_ += (vx * std::cos(midHeading) - vy * std::sin(midHeading)) * dt;
  odometryY_ += (vx * std::sin(midHeading) + vy * std::cos(midHeading)) * dt;
  odometryHeading_ = std::atan2(std::sin(odometryHeading_ + yawRate * dt),
                                std::cos(odometryHeading_ + yawRate * dt));
  odometryDistance_ += std::hypot(vx, vy) * dt;
}

QDoubleSpinBox *MotorControlWindow::calibrationEditor(int motorId) const {
  switch (motorId) {
  case 1:
    return speedCan1Edit_;
  case 2:
    return positionCan2Edit_;
  case 3:
    return speedCan3Edit_;
  case 4:
    return positionCan4Edit_;
  case 5:
    return speedCan5Edit_;
  case 6:
    return positionCan6Edit_;
  case 7:
    return speedCan7Edit_;
  case 8:
    return positionCan8Edit_;
  default:
    return nullptr;
  }
}

bool MotorControlWindow::processCalibrationResponse(
    const MotorPackMsg &packet) {
  if (packet.len < 2 || (packet.data[0] >> 5) != 5) {
    return false;
  }
  if (!calibrationActive_ || packet.id < 1 || packet.id > 8) {
    return true;
  }

  const uint8_t responseError = static_cast<uint8_t>(packet.data[0] & 0x1F);
  if (responseError != 0) {
    finishCalibration(false, QString("CAN %1 rejected the query (error %2).")
                                 .arg(packet.id)
                                 .arg(responseError));
    return true;
  }

  MotorQueryFeedbackFloat feedback{};
  if (!motor_decode_query_feedback_float(&packet, &feedback)) {
    return true;
  }

  const int motorId = static_cast<int>(packet.id);
  const uint8_t expectedCode = ((motorId % 2) != 0)
                                   ? static_cast<uint8_t>(MOTOR_PARAM_SPEED)
                                   : static_cast<uint8_t>(MOTOR_PARAM_POSITION);
  if (feedback.query_code != expectedCode ||
      !calibrationPending_[static_cast<size_t>(motorId - 1)]) {
    return true;
  }
  if (feedback.error != 0 || !std::isfinite(feedback.value)) {
    finishCalibration(
        false, QString("CAN %1 returned an invalid query response (error %2).")
                   .arg(motorId)
                   .arg(feedback.error));
    return true;
  }

  QDoubleSpinBox *editor = calibrationEditor(motorId);
  if (!editor) {
    return true;
  }
  editor->setValue(feedback.value);
  calibrationPending_[static_cast<size_t>(motorId - 1)] = false;

  if (std::none_of(calibrationPending_.begin(), calibrationPending_.end(),
                   [](bool pending) { return pending; })) {
    onSetSpeedClicked();
    onSetDirectionClicked();
    finishCalibration(true, "All eight motor values were calibrated.");
  }
  return true;
}

void MotorControlWindow::finishCalibration(bool success,
                                           const QString &message) {
  if (!calibrationActive_) {
    return;
  }

  calibrationTimer_->stop();
  calibrationActive_ = false;
  if (success) {
    odometryX_ = 0.0;
    odometryY_ = 0.0;
    odometryHeading_ = 0.0;
    odometryDistance_ = 0.0;
    odometryReady_ = false;
    odometryEnabled_ = true;
    odometryClock_.restart();
    updateFramePreview();
  }
  calibrationButton_->setEnabled(true);
  calibrationButton_->setText("Calibration");
  if (calibrationResumeAutoSend_ && networkConnected_) {
    autoSendTimer_->start(currentSendIntervalMs());
  }
  calibrationResumeAutoSend_ = false;

  if (success) {
    QMessageBox::information(this, "Calibration", message);
  } else {
    QMessageBox::warning(this, "Calibration", message);
  }
}

int MotorControlWindow::currentSendIntervalMs() const {
  return sendRateEdit_ ? sendRateEdit_->value() : 10;
}

void MotorControlWindow::onSendRateChanged(int value) {
  const int ms = value;
  const int hz = (ms > 0) ? (1000 / ms) : 0;
  sendRateLabel_->setText(QString("Send rate: %1 ms (%2 Hz)").arg(ms).arg(hz));
}

void MotorControlWindow::onSendRateSetClicked() {
  const int ms = sendRateEdit_->value();
  const int hz = (ms > 0) ? (1000 / ms) : 0;
  sendRateLabel_->setText(QString("Send rate: %1 ms (%2 Hz)").arg(ms).arg(hz));
  if (networkConnected_ && autoSendTimer_->isActive()) {
    autoSendTimer_->start(ms);
  }
}

} // namespace encos
