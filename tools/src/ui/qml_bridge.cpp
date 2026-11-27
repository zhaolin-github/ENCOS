#include "motor_control_window.h"

namespace encos {

QVariantMap MotorControlWindow::qmlState() const {
  QVariantMap state;
  state["transport"] = transportCombo_->currentText();
  state["connected"] = networkConnected_;
  state["status"] = connectionStatusLabel_->text();
  state["networkStatus"] = networkStatusLabel_->text();
  state["localIp"] = localIpLabel_->text();
  state["sendRate"] = sendRateEdit_->value();
  state["initialBearing"] = initialBearingEdit_->value();
  state["t1"] = delayEdits_[0]->value();
  state["t2"] = delayEdits_[1]->value();
  state["t3"] = delayEdits_[2]->value();
  state["framePreview"] = frameText_->toPlainText();
  state["canInterface"] = canInterfaceEdit_->text();
  state["canBitrate"] = canBitrateEdit_->text();
  state["tcpHost"] = tcpHostEdit_->text();
  state["tcpPort"] = tcpPortEdit_->value();
  state["tcpInterface"] = tcpInterfaceCombo_->currentIndex();
  state["udpHost"] = hostEdit_->text();
  state["udpPort"] = portEdit_->value();
  state["udpInterface"] = motorInterfaceCombo_->currentIndex();
  QStringList tcpInterfaces;
  for (int i = 0; i < tcpInterfaceCombo_->count(); ++i)
    tcpInterfaces << tcpInterfaceCombo_->itemText(i);
  state["tcpInterfaces"] = tcpInterfaces;
  QStringList udpInterfaces;
  for (int i = 0; i < motorInterfaceCombo_->count(); ++i)
    udpInterfaces << motorInterfaceCombo_->itemText(i);
  state["udpInterfaces"] = udpInterfaces;
  state["jsonHost"] = jsonHostEdit_->text();
  state["jsonPort"] = jsonPortEdit_->value();
  state["jsonDuration"] = jsonDurationEdit_->value();
  state["jsonRate"] = jsonRateEdit_->currentIndex();
  state["jsonInterface"] = jsonInterfaceEdit_->currentIndex();
  QStringList jsonInterfaces;
  for (int i = 0; i < jsonInterfaceEdit_->count(); ++i)
    jsonInterfaces << jsonInterfaceEdit_->itemText(i);
  state["jsonInterfaces"] = jsonInterfaces;
  state["jsonSending"] = jsonSendButton_->isChecked();
  state["teleHost"] = telemetryHostEdit_->text();
  state["telePort"] = telemetryPortEdit_->value();
  state["teleRate"] = telemetryRateEdit_->currentIndex();
  state["teleInterface"] = telemetryInterfaceEdit_->currentIndex();
  QStringList teleInterfaces;
  for (int i = 0; i < telemetryInterfaceEdit_->count(); ++i)
    teleInterfaces << telemetryInterfaceEdit_->itemText(i);
  state["teleInterfaces"] = teleInterfaces;
  state["teleSending"] = telemetrySendButton_->isChecked();
  state["receiveHost"] = telemetryReceiveHostEdit_->text();
  state["receivePort"] = telemetryReceivePortEdit_->value();
  state["receiveInterface"] = telemetryReceiveInterfaceCombo_->currentIndex();
  QStringList receiveInterfaces;
  for (int i = 0; i < telemetryReceiveInterfaceCombo_->count(); ++i)
    receiveInterfaces << telemetryReceiveInterfaceCombo_->itemText(i);
  state["receiveInterfaces"] = receiveInterfaces;
  state["receiving"] = telemetryReceiveButton_->isChecked();
  state["receiveStatus"] = telemetryReceiveStatusLabel_->text();
  state["saving"] = telemetrySaveButton_->isChecked();
  state["logStatus"] = telemetryLogStatusLabel_->text();
  state["chartSeriesIndex"] = telemetryChartSeriesCombo_->currentIndex();
  state["calibrating"] = calibrationActive_;
  state["positionSpeed"] = positionSpeedEdit_->value();
  state["positionCurrent"] = positionCurrentEdit_->value();
  state["speedCurrent"] = speedCurrentEdit_->value();

  const int positionIds[] = {8, 2, 6, 4};
  const QDoubleSpinBox *positionEdits[] = {positionCan8Edit_, positionCan2Edit_,
                                           positionCan6Edit_,
                                           positionCan4Edit_};
  for (int i = 0; i < 4; ++i)
    state[QString("position%1").arg(positionIds[i])] =
        positionEdits[i]->value();
  const int speedIds[] = {7, 1, 5, 3};
  const QDoubleSpinBox *speedEdits[] = {speedCan7Edit_, speedCan1Edit_,
                                        speedCan5Edit_, speedCan3Edit_};
  for (int i = 0; i < 4; ++i)
    state[QString("speed%1").arg(speedIds[i])] = speedEdits[i]->value();

  QVariantList motors;
  for (const MotorEntry &motor : motorList_) {
    QVariantMap row;
    row["id"] = motor.id;
    row["enabled"] = motor.enabled;
    row["command"] = motor.commandName;
    QStringList bytes;
    for (int i = 0; i < 8; ++i)
      bytes << formatHexByte(motor.rawData[static_cast<size_t>(i)]);
    row["bytes"] = bytes;
    motors << row;
  }
  state["motors"] = motors;

  QVariantList feedback;
  for (int row = 0; row < feedbackTable_->rowCount(); ++row) {
    QVariantList cells;
    for (int col = 0; col < feedbackTable_->columnCount(); ++col) {
      const auto *item = feedbackTable_->item(row, col);
      cells << (item ? item->text() : QString());
    }
    feedback << QVariant(cells);
  }
  state["feedback"] = feedback;

  QVariantList telemetry;
  for (int row = 0; row < telemetryReceiveTable_->rowCount(); ++row) {
    QVariantList cells;
    for (int col = 0; col < telemetryReceiveTable_->columnCount(); ++col) {
      const auto *item = telemetryReceiveTable_->item(row, col);
      cells << (item ? item->text() : QString());
    }
    telemetry << QVariant(cells);
  }
  state["telemetry"] = telemetry;
  QVariantList series;
  for (int i = 0; i < telemetryChartSeriesCombo_->count(); ++i)
    series << telemetryChartSeriesCombo_->itemText(i);
  state["chartSeries"] = series;
  QVariantList samples;
  const QString id = telemetryChartSeriesCombo_->currentData().toString();
  const auto history = telemetryHistory_.value(id);
  for (const auto &sample : history) {
    QVariantMap point;
    point["time"] = sample.arrivalTime.toMSecsSinceEpoch();
    point["value"] = sample.value;
    samples << point;
  }
  state["chartSamples"] = samples;
  state["now"] = QDateTime::currentMSecsSinceEpoch();
  return state;
}

void MotorControlWindow::qmlSetValue(const QString &key,
                                     const QVariant &value) {
  if (key == "transport") {
    const int index = transportCombo_->findText(value.toString());
    if (index >= 0 && index != transportCombo_->currentIndex()) {
      if (networkConnected_) {
        connectButton_->setChecked(false);
        onNetworkToggleClicked();
      }
      transportCombo_->setCurrentIndex(index);
      setConnectionStatus(false, "DISCONNECTED");
      updateFramePreview();
    }
    return;
  }
  const QHash<QString, QLineEdit *> textFields = {
      {"canInterface", canInterfaceEdit_},
      {"canBitrate", canBitrateEdit_},
      {"tcpHost", tcpHostEdit_},
      {"udpHost", hostEdit_},
      {"jsonHost", jsonHostEdit_},
      {"teleHost", telemetryHostEdit_},
      {"receiveHost", telemetryReceiveHostEdit_}};
  if (auto *field = textFields.value(key, nullptr)) {
    field->setText(value.toString());
    return;
  }
  const QHash<QString, QSpinBox *> integerFields = {
      {"tcpPort", tcpPortEdit_},
      {"udpPort", portEdit_},
      {"sendRate", sendRateEdit_},
      {"jsonPort", jsonPortEdit_},
      {"telePort", telemetryPortEdit_},
      {"receivePort", telemetryReceivePortEdit_}};
  if (auto *field = integerFields.value(key, nullptr)) {
    field->setValue(value.toInt());
    return;
  }
  const QHash<QString, QDoubleSpinBox *> decimalFields = {
      {"initialBearing", initialBearingEdit_},
      {"t1", delayEdits_[0]},
      {"t2", delayEdits_[1]},
      {"t3", delayEdits_[2]},
      {"jsonDuration", jsonDurationEdit_},
      {"positionSpeed", positionSpeedEdit_},
      {"positionCurrent", positionCurrentEdit_},
      {"speedCurrent", speedCurrentEdit_},
      {"position8", positionCan8Edit_},
      {"position2", positionCan2Edit_},
      {"position6", positionCan6Edit_},
      {"position4", positionCan4Edit_},
      {"speed7", speedCan7Edit_},
      {"speed1", speedCan1Edit_},
      {"speed5", speedCan5Edit_},
      {"speed3", speedCan3Edit_}};
  if (auto *field = decimalFields.value(key, nullptr)) {
    field->setValue(value.toDouble());
    return;
  }
  const QHash<QString, QComboBox *> comboFields = {
      {"tcpInterface", tcpInterfaceCombo_},
      {"udpInterface", motorInterfaceCombo_},
      {"jsonRate", jsonRateEdit_},
      {"jsonInterface", jsonInterfaceEdit_},
      {"teleRate", telemetryRateEdit_},
      {"teleInterface", telemetryInterfaceEdit_},
      {"receiveInterface", telemetryReceiveInterfaceCombo_},
      {"chartSeriesIndex", telemetryChartSeriesCombo_}};
  if (auto *field = comboFields.value(key, nullptr)) {
    field->setCurrentIndex(value.toInt());
    return;
  }
  if (key.startsWith("motor.")) {
    const QStringList parts = key.split('.');
    if (parts.size() < 3)
      return;
    bool ok = false;
    const int row = parts[1].toInt(&ok);
    if (!ok || row < 0 || row >= motorMatrix_->rowCount())
      return;
    if (parts[2] == "enabled") {
      if (auto *box =
              qobject_cast<QCheckBox *>(motorMatrix_->cellWidget(row, 0)))
        box->setChecked(value.toBool());
    } else if (parts[2] == "command") {
      if (auto *box =
              qobject_cast<QComboBox *>(motorMatrix_->cellWidget(row, 3)))
        box->setCurrentText(value.toString());
    } else if (parts[2].startsWith("byte")) {
      const int byte = parts[2].mid(4).toInt(&ok);
      if (ok && byte >= 0 && byte < 8)
        motorMatrix_->item(row, byte + 4)->setText(value.toString());
    }
  }
}

void MotorControlWindow::qmlAction(const QString &action) {
  if (action == "connect")
    connectButton_->click();
  else if (action == "send")
    onSendClicked();
  else if (action == "stopSending")
    onStopSendingClicked();
  else if (action == "selectAll")
    onSelectAllClicked();
  else if (action == "clearAll")
    onClearAllClicked();
  else if (action == "setDirection")
    onSetDirectionClicked();
  else if (action == "setSpeed")
    onSetSpeedClicked();
  else if (action == "up")
    onArrowUpClicked();
  else if (action == "down")
    onArrowDownClicked();
  else if (action == "left")
    onArrowLeftClicked();
  else if (action == "right")
    onArrowRightClicked();
  else if (action == "calibrate")
    onCalibrationClicked();
  else if (action == "emergencyStop")
    onStopClicked();
  else if (action == "setBitrate")
    onCanBitrateSetClicked();
  else if (action == "setSendRate")
    onSendRateSetClicked();
  else if (action == "json")
    jsonSendButton_->click();
  else if (action == "tele")
    telemetrySendButton_->click();
  else if (action == "receive")
    telemetryReceiveButton_->click();
  else if (action == "saveTelemetry")
    telemetrySaveButton_->click();
  else if (action == "saveFeedback")
    onSaveFeedbackClicked();
}

} // namespace encos
