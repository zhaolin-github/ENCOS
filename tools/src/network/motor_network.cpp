#include "motor_control_window.h"

namespace encos {

void MotorControlWindow::onUdpReadyRead() {
  while (udpSocket_->hasPendingDatagrams()) {
    QByteArray datagram;
    datagram.resize(static_cast<int>(udpSocket_->pendingDatagramSize()));
    udpSocket_->readDatagram(datagram.data(), datagram.size());
    processPackedFrames(datagram.constData(), datagram.size());
  }
}

void MotorControlWindow::onTcpReadyRead() {
  tcpReceiveBuffer_.append(tcpSocket_->readAll());
  processPackedFrames(tcpReceiveBuffer_.constData(), tcpReceiveBuffer_.size(),
                      true);
}

void MotorControlWindow::onTelemetryReadyRead() {
  while (telemetryReceiveSocket_->hasPendingDatagrams()) {
    const QNetworkDatagram datagram =
        telemetryReceiveSocket_->receiveDatagram();
    processTelemetryDatagram(datagram.data(), datagram.senderAddress(),
                             datagram.senderPort());
  }
}

void MotorControlWindow::onCanReadyRead() {
#ifdef Q_OS_LINUX
  while (true) {
    struct can_frame frame {};
    const ssize_t bytesRead =
        ::recv(canSocket_, &frame, sizeof(frame), MSG_DONTWAIT);
    if (bytesRead < 0) {
      if (errno == EAGAIN || errno == EWOULDBLOCK) {
        break;
      }
      setConnectionStatus(false, "CAN RX ERROR");
      break;
    }
    if (bytesRead != static_cast<ssize_t>(sizeof(frame))) {
      break;
    }
    if ((frame.can_id & (CAN_RTR_FLAG | CAN_ERR_FLAG)) != 0u) {
      continue;
    }

    MotorPackMsg packet{};
    packet.id = (frame.can_id & CAN_EFF_FLAG) != 0u
                    ? (frame.can_id & CAN_EFF_MASK)
                    : (frame.can_id & CAN_SFF_MASK);
    packet.frame_flags =
        (frame.can_id & CAN_EFF_FLAG) != 0u ? MOTOR_CAN_FLAG_EFF : 0;
    packet.len = frame.can_dlc > 8 ? 8 : frame.can_dlc;
    std::memcpy(packet.data, frame.data, packet.len);
    updateFeedbackFromPacket(packet);
  }
#endif
}

void MotorControlWindow::startTelemetryReceive() {
  const QHostAddress group(telemetryReceiveHostEdit_->text().trimmed());
  if (group.isNull() || group.protocol() != QAbstractSocket::IPv4Protocol ||
      !group.isMulticast()) {
    setTelemetryReceiveStatus("INVALID MULTICAST IP", false);
    telemetryReceiveButton_->setChecked(false);
    return;
  }

  telemetryReceiveSocket_->close();
  const quint16 port = static_cast<quint16>(telemetryReceivePortEdit_->value());
  if (!telemetryReceiveSocket_->bind(QHostAddress::AnyIPv4, port,
                                     QUdpSocket::ShareAddress |
                                         QUdpSocket::ReuseAddressHint)) {
    setTelemetryReceiveStatus(
        QString("BIND FAILED: %1").arg(telemetryReceiveSocket_->errorString()),
        false);
    telemetryReceiveButton_->setChecked(false);
    return;
  }

  const int interfaceIndex =
      telemetryReceiveInterfaceCombo_->currentData().toInt();
  const bool joined =
      interfaceIndex > 0
          ? telemetryReceiveSocket_->joinMulticastGroup(
                group, QNetworkInterface::interfaceFromIndex(interfaceIndex))
          : telemetryReceiveSocket_->joinMulticastGroup(group);
  if (!joined) {
    const QString error = telemetryReceiveSocket_->errorString();
    telemetryReceiveSocket_->close();
    setTelemetryReceiveStatus(QString("JOIN FAILED: %1").arg(error), false);
    telemetryReceiveButton_->setChecked(false);
    return;
  }

  telemetryReceiveGroup_ = group;
  telemetryReceiveInterfaceIndex_ = interfaceIndex;
  telemetryReceiveHostEdit_->setEnabled(false);
  telemetryReceivePortEdit_->setEnabled(false);
  telemetryReceiveInterfaceCombo_->setEnabled(false);
  telemetryReceiveButton_->setText("Leave multicast");
  telemetrySaveButton_->setEnabled(true);
  setTelemetryReceiveStatus(
      QString("JOINED %1:%2").arg(group.toString()).arg(port), true);
}

void MotorControlWindow::stopTelemetryReceive() {
  if (telemetryReceiveSocket_->state() == QAbstractSocket::BoundState &&
      !telemetryReceiveGroup_.isNull()) {
    if (telemetryReceiveInterfaceIndex_ > 0) {
      telemetryReceiveSocket_->leaveMulticastGroup(
          telemetryReceiveGroup_, QNetworkInterface::interfaceFromIndex(
                                      telemetryReceiveInterfaceIndex_));
    } else {
      telemetryReceiveSocket_->leaveMulticastGroup(telemetryReceiveGroup_);
    }
  }
  telemetryReceiveSocket_->close();
  telemetryReceiveGroup_ = QHostAddress();
  telemetryReceiveInterfaceIndex_ = 0;
  telemetryReceiveHostEdit_->setEnabled(true);
  telemetryReceivePortEdit_->setEnabled(true);
  telemetryReceiveInterfaceCombo_->setEnabled(true);
  telemetryReceiveButton_->setChecked(false);
  telemetryReceiveButton_->setText("Join multicast");
  telemetrySaveButton_->setChecked(false);
  telemetrySaveButton_->setText("Save to file");
  telemetrySaveButton_->setStyleSheet("");
  telemetrySaveButton_->setEnabled(false);
  setTelemetryReceiveStatus("NOT JOINED", false);
}

void MotorControlWindow::processTelemetryDatagram(const QByteArray &payload,
                                                  const QHostAddress &sender,
                                                  quint16 senderPort) {
  QJsonParseError parseError{};
  const QJsonDocument document = QJsonDocument::fromJson(payload, &parseError);
  if (parseError.error != QJsonParseError::NoError || !document.isArray()) {
    setTelemetryReceiveStatus(QString("INVALID JSON from %1:%2")
                                  .arg(sender.toString())
                                  .arg(senderPort),
                              true);
    return;
  }

  const QDateTime arrivalTime = QDateTime::currentDateTime();
  int accepted = 0;
  int rejected = 0;
  const QJsonArray fields = document.array();
  for (const QJsonValue &value : fields) {
    if (!value.isObject()) {
      ++rejected;
      continue;
    }
    const QJsonObject field = value.toObject();
    const QString id = field.value("iD").toString();
    const QString name = field.value("name").toString();
    const QString measure = field.value("measure").toString();
    const QString receiverText = field.value("receiverTime").toString();
    const QString satelliteText = field.value("satelliteTime").toString();
    if (id.isEmpty() || name.isEmpty() || !field.contains("measure") ||
        receiverText.isEmpty() || satelliteText.isEmpty() ||
        !field.contains("value")) {
      ++rejected;
      continue;
    }

    int row = telemetryRowById_.value(id, -1);
    if (row < 0) {
      row = telemetryReceiveTable_->rowCount();
      telemetryReceiveTable_->insertRow(row);
      telemetryRowById_.insert(id, row);
    }
    const QStringList cells = {receiverText, satelliteText, name,
                               field.value("value").toVariant().toString()};
    for (int column = 0; column < cells.size(); ++column) {
      if (!telemetryReceiveTable_->item(row, column)) {
        telemetryReceiveTable_->setItem(row, column,
                                        new QTableWidgetItem(cells[column]));
      } else {
        telemetryReceiveTable_->item(row, column)->setText(cells[column]);
      }
    }

    telemetryNameById_.insert(id, name);
    telemetryMeasureById_.insert(id, measure);
    if (!field.value("value").isDouble()) {
      telemetryHistory_.remove(id);
    } else {
      QVector<TelemetryChartSample> &history = telemetryHistory_[id];
      history.append({arrivalTime, field.value("value").toDouble()});
      const QDateTime cutoff =
          arrivalTime.addMSecs(-TelemetryChartWidget::kWindowMs);
      int expired = 0;
      while (expired < history.size() &&
             history[expired].arrivalTime < cutoff) {
        ++expired;
      }
      if (expired > 0) {
        history.remove(0, expired);
      }
    }

    int seriesIndex = telemetryChartSeriesCombo_->findData(id);
    if (seriesIndex < 0) {
      telemetryChartSeriesCombo_->addItem(name, id);
    } else {
      telemetryChartSeriesCombo_->setItemText(seriesIndex, name);
    }
    ++accepted;
  }

  telemetryReceiveTable_->scrollToBottom();
  if (accepted > 0 && telemetrySaveButton_->isChecked()) {
    appendTelemetryLog(document, arrivalTime);
  }
  updateTelemetryChart();
  setTelemetryReceiveStatus(
      QString("%1 fields from %2:%3%4")
          .arg(accepted)
          .arg(sender.toString())
          .arg(senderPort)
          .arg(rejected > 0 ? QString(" (%1 invalid skipped)").arg(rejected)
                            : QString()),
      true);
}

void MotorControlWindow::appendTelemetryLog(const QJsonDocument &document,
                                            const QDateTime &arrivalTime) {
  const QString stamp = arrivalTime.toString("yyyy-MM-dd_HH-mm-ss-zzz");
  if (telemetryLogFolder_.isEmpty()) {
    QString documents =
        QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    if (documents.isEmpty()) {
      documents = QDir::homePath();
    }
    telemetryLogFolder_ = QDir(documents).filePath("ENCOS/JSON_TELE/" + stamp);
    if (!QDir().mkpath(telemetryLogFolder_)) {
      telemetryLogStatusLabel_->setText("Log error: cannot create " +
                                        telemetryLogFolder_);
      telemetryLogFolder_.clear();
      return;
    }
  }

  constexpr qint64 kRotationMs = 30 * 60 * 1000;
  if (telemetryLogFilePath_.isEmpty() ||
      telemetryLogFileStarted_.msecsTo(arrivalTime) >= kRotationMs) {
    telemetryLogFilePath_ =
        QDir(telemetryLogFolder_).filePath(stamp + ".jsonl");
    telemetryLogFileStarted_ = arrivalTime;
  }

  QFile file(telemetryLogFilePath_);
  const QByteArray line = document.toJson(QJsonDocument::Compact) + '\n';
  if (!file.open(QIODevice::WriteOnly | QIODevice::Append) ||
      file.write(line) != line.size()) {
    telemetryLogStatusLabel_->setText("Log error: " + file.errorString());
    return;
  }
  telemetryLogStatusLabel_->setText("Log folder: " + telemetryLogFolder_);
}

bool MotorControlWindow::prepareJsonSocket(QUdpSocket *socket,
                                           const QComboBox *interfaceCombo) {
  socket->close();
  const QString sourceIp = interfaceCombo->currentData().toString();
  if (sourceIp.isEmpty()) {
    return true;
  }
  const QHostAddress sourceAddress(sourceIp);
  if (!socket->bind(sourceAddress, 0)) {
    return false;
  }
  for (const QNetworkInterface &iface : QNetworkInterface::allInterfaces()) {
    for (const QNetworkAddressEntry &entry : iface.addressEntries()) {
      if (entry.ip() == sourceAddress) {
        socket->setMulticastInterface(iface);
        return socket->error() == QAbstractSocket::UnknownSocketError;
      }
    }
  }
  socket->close();
  return false;
}

void MotorControlWindow::startJsonBroadcast() {
  const QHostAddress address(jsonHostEdit_->text().trimmed());
  if (address.isNull() || address.protocol() != QAbstractSocket::IPv4Protocol) {
    stopJsonBroadcast();
    QMessageBox::warning(this, "JSON CMD",
                         "Enter a valid IPv4 destination address.");
    return;
  }
  const QString sourceIp = jsonInterfaceEdit_->currentData().toString();
  if (!prepareJsonSocket(jsonSocket_, jsonInterfaceEdit_)) {
    const QString error = jsonSocket_->errorString();
    stopJsonBroadcast();
    QMessageBox::warning(
        this, "JSON CMD",
        QString("Cannot use outgoing address %1: %2").arg(sourceIp, error));
    return;
  }
  jsonAddress_ = address;
  jsonDestinationPort_ = static_cast<quint16>(jsonPortEdit_->value());
  jsonHostEdit_->setEnabled(false);
  jsonPortEdit_->setEnabled(false);
  jsonDurationEdit_->setEnabled(false);
  jsonRateEdit_->setEnabled(false);
  jsonInterfaceEdit_->setEnabled(false);
  jsonSendButton_->setText("Stop JSON CMD");
  jsonElapsed_.start();
  if (jsonDurationEdit_->value() > 0.0) {
    jsonDeadlineTimer_->start(
        static_cast<int>(std::ceil(jsonDurationEdit_->value() * 1000.0)));
  }
  jsonBlinkTimer_->start(300);
  sendJsonDatagram();
  if (jsonSendButton_->isChecked()) {
    jsonTimer_->start(1000 / jsonRateEdit_->currentData().toInt());
  }
}

void MotorControlWindow::stopJsonBroadcast() {
  jsonTimer_->stop();
  jsonDeadlineTimer_->stop();
  jsonBlinkTimer_->stop();
  jsonBlinkOn_ = false;
  jsonSendButton_->setChecked(false);
  jsonSendButton_->setText("Start JSON CMD");
  jsonSendButton_->setStyleSheet("");
  jsonHostEdit_->setEnabled(true);
  jsonPortEdit_->setEnabled(true);
  jsonDurationEdit_->setEnabled(true);
  jsonRateEdit_->setEnabled(true);
  jsonInterfaceEdit_->setEnabled(true);
  jsonSocket_->close();
}

void MotorControlWindow::sendJsonDatagram() {
  if (jsonDurationEdit_->value() > 0.0 &&
      jsonElapsed_.elapsed() >=
          static_cast<qint64>(jsonDurationEdit_->value() * 1000.0)) {
    stopJsonBroadcast();
    return;
  }
  const QByteArray payload = buildJsonCommand().toJson(QJsonDocument::Compact);
  const qint64 sent =
      jsonSocket_->writeDatagram(payload, jsonAddress_, jsonDestinationPort_);
  if (sent != payload.size()) {
    const QString error = jsonSocket_->errorString();
    stopJsonBroadcast();
    QMessageBox::warning(
        this, "JSON CMD",
        QString("Failed to send JSON datagram to %1:%2 via %3: %4")
            .arg(jsonAddress_.toString())
            .arg(jsonDestinationPort_)
            .arg(jsonInterfaceEdit_->currentText(), error));
  }
}

void MotorControlWindow::startTelemetryBroadcast() {
  const QHostAddress address(telemetryHostEdit_->text().trimmed());
  if (address.isNull() || address.protocol() != QAbstractSocket::IPv4Protocol) {
    stopTelemetryBroadcast();
    QMessageBox::warning(this, "JSON TELE",
                         "Enter a valid IPv4 destination address.");
    return;
  }
  const QString sourceIp = telemetryInterfaceEdit_->currentData().toString();
  if (!prepareJsonSocket(telemetrySocket_, telemetryInterfaceEdit_)) {
    const QString error = telemetrySocket_->errorString();
    stopTelemetryBroadcast();
    QMessageBox::warning(
        this, "JSON TELE",
        QString("Cannot use outgoing address %1: %2").arg(sourceIp, error));
    return;
  }
  telemetryAddress_ = address;
  telemetryDestinationPort_ = static_cast<quint16>(telemetryPortEdit_->value());
  telemetryHostEdit_->setEnabled(false);
  telemetryPortEdit_->setEnabled(false);
  telemetryRateEdit_->setEnabled(false);
  telemetryInterfaceEdit_->setEnabled(false);
  telemetrySendButton_->setText("Stop JSON TELE");
  sendTelemetryDatagram();
  if (telemetrySendButton_->isChecked()) {
    telemetryBlinkTimer_->start(300);
    telemetryTimer_->start(1000 / telemetryRateEdit_->currentData().toInt());
  }
}

void MotorControlWindow::stopTelemetryBroadcast() {
  ++telemetryGeneration_;
  telemetryTimer_->stop();
  telemetryBlinkTimer_->stop();
  telemetryBlinkOn_ = false;
  telemetrySendButton_->setChecked(false);
  telemetrySendButton_->setText("Start JSON TELE");
  telemetrySendButton_->setStyleSheet("");
  telemetryHostEdit_->setEnabled(true);
  telemetryPortEdit_->setEnabled(true);
  telemetryRateEdit_->setEnabled(true);
  telemetryInterfaceEdit_->setEnabled(true);
  telemetrySocket_->close();
}

void MotorControlWindow::sendTelemetryDatagram() {
  const QByteArray payload =
      buildJsonTelemetry().toJson(QJsonDocument::Compact);
  const int delay = feedbackDelayMs();
  if (delay > 0) {
    const quint64 generation = telemetryGeneration_;
    QTimer::singleShot(delay, this, [this, payload, generation]() {
      if (telemetrySendButton_->isChecked() &&
          generation == telemetryGeneration_) {
        const qint64 sent = telemetrySocket_->writeDatagram(
            payload, telemetryAddress_, telemetryDestinationPort_);
        if (sent != payload.size()) {
          const QString error = telemetrySocket_->errorString();
          stopTelemetryBroadcast();
          QMessageBox::warning(this, "JSON TELE", error);
        }
      }
    });
    return;
  }
  const qint64 sent = telemetrySocket_->writeDatagram(
      payload, telemetryAddress_, telemetryDestinationPort_);
  if (sent != payload.size()) {
    const QString error = telemetrySocket_->errorString();
    stopTelemetryBroadcast();
    QMessageBox::warning(
        this, "JSON TELE",
        QString("Failed to send JSON datagram to %1:%2 via %3: %4")
            .arg(telemetryAddress_.toString())
            .arg(telemetryDestinationPort_)
            .arg(telemetryInterfaceEdit_->currentText(), error));
  }
}

void MotorControlWindow::processPackedFrames(const char *bytes, int size,
                                             bool keepRemainder) {
  const int frameSize = static_cast<int>(sizeof(MotorPackMsg));
  int offset = 0;
  while (offset + frameSize <= size) {
    MotorPackMsg packet{};
    std::memcpy(&packet, bytes + offset, frameSize);
    if (packet.len <= sizeof(packet.data)) {
      updateFeedbackFromPacket(packet);
    }
    offset += frameSize;
  }

  if (keepRemainder) {
    tcpReceiveBuffer_.remove(0, offset);
  }
}

void MotorControlWindow::updateFeedbackFromPacket(const MotorPackMsg &packet) {
  if (packet.id < 1 || packet.id > static_cast<uint32_t>(motorList_.size()) ||
      packet.len > 8) {
    return;
  }

  const int delay = feedbackDelayMs();
  if (packet.len >= 2 && (packet.data[0] >> 5) == 5) {
    if (delay == 0) {
      processCalibrationResponse(packet);
    } else {
      QTimer::singleShot(delay, this,
                         [this, packet]() { processCalibrationResponse(packet); });
    }
    return;
  }

  if (packet.len < 8) {
    return;
  }
  const int row = static_cast<int>(packet.id) - 1;
  MotorRanges ranges{};
  const float currentRange =
      motor_get_model_ranges(motorList_[row].model, &ranges)
          ? ranges.current.max
          : 40.0f;
  MotorFeedback1 decoded{};
  if (!motor_decode_feedback1(&packet, currentRange, &decoded)) {
    return;
  }

  MotorFeedbackState &state = rawFeedbackStates_[static_cast<size_t>(row)];
  state.packet = packet;
  state.decoded = decoded;
  state.receivedAt = QDateTime::currentDateTime();
  state.received = true;
  if (delay == 0) {
    publishFeedback(state, row);
  } else {
    const MotorFeedbackState snapshot = state;
    QTimer::singleShot(delay, this,
                       [this, snapshot, row]() { publishFeedback(snapshot, row); });
  }
}

void MotorControlWindow::publishFeedback(const MotorFeedbackState &state,
                                         int row) {
  feedbackStates_[static_cast<size_t>(row)] = state;
  feedbackStates_[static_cast<size_t>(row)].receivedAt =
      QDateTime::currentDateTime();
  updateFeedbackTable();
}

int MotorControlWindow::feedbackDelayMs() const {
  return qRound((delayEdits_[1]->value() + delayEdits_[2]->value()) * 1000.0);
}

bool MotorControlWindow::sendCanFrame(const MotorPackMsg &packet,
                                      int &sentCount) {
#ifdef Q_OS_LINUX
  if (!ensureCanSocketOpen()) {
    return false;
  }

  struct can_frame frame {};
  frame.can_id = packet.id;
  if ((packet.frame_flags & MOTOR_CAN_FLAG_EFF) != 0u) {
    frame.can_id |= CAN_EFF_FLAG;
  }
  if ((packet.frame_flags & MOTOR_CAN_FLAG_RTR) != 0u) {
    frame.can_id |= CAN_RTR_FLAG;
  }
  frame.can_dlc = static_cast<__u8>(packet.len);
  std::memset(frame.data, 0, sizeof(frame.data));
  for (uint8_t i = 0; i < packet.len; ++i) {
    frame.data[i] = packet.data[i];
  }

  const ssize_t written = ::write(canSocket_, &frame, sizeof(frame));
  if (written <= 0) {
    return false;
  }
  sentCount += 1;
  return true;
#else
  Q_UNUSED(packet);
  Q_UNUSED(sentCount);
  return false;
#endif
}

void MotorControlWindow::sendCurrentFrame() {
  if (calibrationActive_) {
    return;
  }

  QByteArray payload;
  QList<int> successfulRows;

  for (int i = 0; i < motorList_.size(); ++i) {
    const auto &motor = motorList_[i];
    if (!motor.enabled) {
      applyMotorRowVisualState(i, "idle");
      continue;
    }
    const QByteArray packetBytes =
        buildMotorPacketBytes(motor, motor.commandName, motor.param1,
                              motor.param2, motor.param3, motor.param4);
    payload.append(packetBytes);
    successfulRows << i;
  }

  if (payload.isEmpty()) {
    QMessageBox::warning(
        this, "No motor selected",
        "Please enable at least one motor in the selection matrix.");
    return;
  }

  const int transport = transportCombo_->currentData().toInt();
  const QHostAddress udpHost(hostEdit_->text());
  const quint16 udpPort = static_cast<quint16>(portEdit_->value());
  const QHostAddress tcpHost(tcpHostEdit_->text().trimmed());
  const quint16 tcpPort = static_cast<quint16>(tcpPortEdit_->value());
  const QString tcpSourceIp = tcpInterfaceCombo_->currentData().toString();
  const int delay = qRound(delayEdits_[0]->value() * 1000.0);
  if (delay > 0) {
    QTimer::singleShot(delay, this, [this, payload, successfulRows, transport,
                                    udpHost, udpPort, tcpHost, tcpPort,
                                    tcpSourceIp]() {
      dispatchMotorFrame(payload, successfulRows, transport, udpHost, udpPort,
                         tcpHost, tcpPort, tcpSourceIp);
    });
  } else {
    dispatchMotorFrame(payload, successfulRows, transport, udpHost, udpPort,
                       tcpHost, tcpPort, tcpSourceIp);
  }
  if (!autoSendTimer_->isActive() && networkConnected_) {
    autoSendTimer_->start(currentSendIntervalMs());
  }
}

void MotorControlWindow::dispatchMotorFrame(const QByteArray &payload,
                                            const QList<int> &successfulRows,
                                            int transport,
                                            const QHostAddress &udpHost,
                                            quint16 udpPort,
                                            const QHostAddress &tcpHost,
                                            quint16 tcpPort,
                                            const QString &tcpSourceIp) {
  const bool udpMode = (transport == static_cast<int>(TransportMode::UdpCan));
  const bool tcpMode = (transport == static_cast<int>(TransportMode::TcpTcp));
  const bool canMode =
      (transport == static_cast<int>(TransportMode::CanSocketCan));
  bool sendOk = false;

  if (udpMode) {
    const qint64 sent =
        prepareMotorUdp()
            ? udpSocket_->writeDatagram(payload, udpHost, udpPort)
            : -1;
    sendOk = (sent == payload.size());
    if (sendOk) {
      setConnectionStatus(true, "CONNECTED");
      for (int row : successfulRows) {
        applyMotorRowVisualState(row, "success");
      }
    } else {
      setConnectionStatus(false, "FAILED");
      for (int row : successfulRows) {
        applyMotorRowVisualState(row, "fail");
      }
      QMessageBox::warning(this, "UDP send failed",
                           QString("Failed to send %1 bytes to %2:%3: %4")
                               .arg(payload.size())
                               .arg(hostEdit_->text())
                               .arg(portEdit_->value())
                               .arg(udpSocket_->errorString()));
    }
  } else if (tcpMode) {
    if (connectMotorTcp(tcpHost, tcpPort, tcpSourceIp)) {
      const qint64 queued = tcpSocket_->write(payload);
      tcpSocket_->waitForBytesWritten(1000);
      if (queued == payload.size()) {
        sendOk = true;
        setConnectionStatus(true, "CONNECTED");
        for (int row : successfulRows) {
          applyMotorRowVisualState(row, "success");
        }
      }
    } else {
      setConnectionStatus(false, "FAILED");
      for (int row : successfulRows) {
        applyMotorRowVisualState(row, "fail");
      }
      QMessageBox::warning(this, "TCP connect failed",
                           QString("Unable to connect to TCP target: %1")
                               .arg(tcpSocket_->errorString()));
    }
  } else if (canMode) {
    int sentFrames = 0;
    bool ok = true;
    for (int index = 0; index < successfulRows.size(); ++index) {
      const int row = successfulRows[index];
      MotorPackMsg packet{};
      std::memcpy(&packet,
                  payload.constData() + index * sizeof(MotorPackMsg),
                  sizeof(packet));
      if (!sendCanFrame(packet, sentFrames)) {
        ok = false;
        applyMotorRowVisualState(row, "fail");
        setConnectionStatus(false, "FAILED");
        QMessageBox::warning(this, "SocketCAN send failed",
                             QString("Failed to send CAN frame on %1")
                                 .arg(canInterfaceEdit_->text()));
        break;
      }
      applyMotorRowVisualState(row, "success");
    }
    sendOk = ok && (sentFrames > 0);
    if (sendOk) {
      setConnectionStatus(true, "CONNECTED");
    }
  }

  if (!sendOk) {
    return;
  }

}

bool MotorControlWindow::prepareMotorUdp() {
  const QString sourceIp = motorInterfaceCombo_->currentData().toString();
  if (sourceIp == udpSourceIp_ &&
      (sourceIp.isEmpty() ||
       udpSocket_->state() == QAbstractSocket::BoundState)) {
    return true;
  }
  udpSocket_->close();
  udpSourceIp_.clear();
  if (sourceIp.isEmpty()) {
    return true;
  }
  if (!udpSocket_->bind(QHostAddress(sourceIp), 0)) {
    return false;
  }
  udpSourceIp_ = sourceIp;
  return true;
}

bool MotorControlWindow::connectMotorTcp() {
  return connectMotorTcp(QHostAddress(tcpHostEdit_->text().trimmed()),
                         static_cast<quint16>(tcpPortEdit_->value()),
                         tcpInterfaceCombo_->currentData().toString());
}

bool MotorControlWindow::connectMotorTcp(const QHostAddress &target,
                                         quint16 port,
                                         const QString &sourceIp) {
  if (target.isNull()) {
    return false;
  }
  if (tcpSocket_->state() == QAbstractSocket::ConnectedState &&
      tcpSourceIp_ == sourceIp && tcpSocket_->peerAddress() == target &&
      tcpSocket_->peerPort() == port) {
    return true;
  }
  tcpSocket_->abort();
  tcpSourceIp_.clear();
  if (!sourceIp.isEmpty()) {
    if (!tcpSocket_->bind(QHostAddress(sourceIp), 0)) {
      return false;
    }
    tcpSourceIp_ = sourceIp;
  }
  tcpSocket_->connectToHost(target, port);
  return tcpSocket_->waitForConnected(1000);
}

bool MotorControlWindow::probeNetwork() {
  const int transport = transportCombo_->currentData().toInt();

  if (transport == static_cast<int>(TransportMode::UdpCan)) {
    const QHostAddress host(hostEdit_->text());
    if (host.isNull() || !prepareMotorUdp()) {
      return false;
    }
    QByteArray ping("NET_CHECK");
    const qint64 sent =
        udpSocket_->writeDatagram(ping, host, portEdit_->value());
    return sent == ping.size();
  }

  if (transport == static_cast<int>(TransportMode::CanSocketCan)) {
    return ensureCanSocketOpen();
  }

  return connectMotorTcp();
}

bool MotorControlWindow::ensureCanSocketOpen() {
#ifdef Q_OS_LINUX
  if (canSocket_ >= 0) {
    return true;
  }
  const QByteArray iface = canInterfaceEdit_->text().trimmed().toLocal8Bit();
  if (iface.isEmpty()) {
    return false;
  }
  const int fd = socket(PF_CAN, SOCK_RAW, CAN_RAW);
  if (fd < 0) {
    return false;
  }
  struct ifreq ifr {};
  std::snprintf(ifr.ifr_name, IFNAMSIZ, "%s", iface.constData());
  if (ioctl(fd, SIOCGIFINDEX, &ifr) < 0) {
    ::close(fd);
    return false;
  }
  struct sockaddr_can addr {};
  addr.can_family = AF_CAN;
  addr.can_ifindex = ifr.ifr_ifindex;
  if (bind(fd, reinterpret_cast<struct sockaddr *>(&addr), sizeof(addr)) < 0) {
    ::close(fd);
    return false;
  }
  canSocket_ = fd;
  canReadNotifier_ =
      new QSocketNotifier(canSocket_, QSocketNotifier::Read, this);
  connect(canReadNotifier_, SIGNAL(activated(int)), this,
          SLOT(onCanReadyRead()));
  return true;
#else
  return false;
#endif
}

void MotorControlWindow::closeCanSocket() {
  if (canReadNotifier_) {
    canReadNotifier_->setEnabled(false);
    delete canReadNotifier_;
    canReadNotifier_ = nullptr;
  }
  if (canSocket_ >= 0) {
#ifdef Q_OS_LINUX
    ::close(canSocket_);
#endif
    canSocket_ = -1;
  }
}

bool MotorControlWindow::applySocketCanBitrate() {
#ifdef Q_OS_LINUX
  const QString iface = canInterfaceEdit_->text().trimmed();
  const QString bitrateText = canBitrateEdit_->text().trimmed();
  if (iface.isEmpty() || bitrateText.isEmpty()) {
    return false;
  }

  if (iface.startsWith("vcan")) {
    const QNetworkInterface virtualCan =
        QNetworkInterface::interfaceFromName(iface);
    return virtualCan.isValid() &&
           ((virtualCan.flags() & QNetworkInterface::IsUp) != 0);
  }

  bool ok = false;
  const int bitrate = bitrateText.toInt(&ok);
  if (!ok || bitrate <= 0) {
    return false;
  }

  QProcess proc;
  proc.start("ip", {"link", "set", iface, "down"});
  if (!proc.waitForFinished(2000) || proc.exitCode() != 0) {
    return false;
  }

  proc.start("ip", {"link", "set", iface, "up", "type", "can", "bitrate",
                    QString::number(bitrate)});
  if (!proc.waitForFinished(2000) || proc.exitCode() != 0) {
    return false;
  }

  return true;
#else
  return false;
#endif
}

void MotorControlWindow::onCanBitrateSetClicked() {
  const bool ok = applySocketCanBitrate();
  if (ok) {
    QMessageBox::information(this, "SocketCAN bitrate",
                             QString("Applied bitrate %1 to %2.")
                                 .arg(canBitrateEdit_->text().trimmed())
                                 .arg(canInterfaceEdit_->text().trimmed()));
  } else {
    QMessageBox::warning(
        this, "SocketCAN bitrate",
        QString("Failed to set bitrate on %1. Ensure the interface exists and "
                "the program has permission to run 'ip link set'.")
            .arg(canInterfaceEdit_->text().trimmed()));
  }
}

void MotorControlWindow::onNetworkToggleClicked() {
  if (connectButton_->isChecked()) {
    if (transportCombo_->currentData().toInt() ==
        static_cast<int>(TransportMode::CanSocketCan)) {
      if (!applySocketCanBitrate()) {
        QMessageBox::warning(this, "SocketCAN bitrate",
                             QString("Bitrate could not be applied to %1. "
                                     "Check interface name and privileges.")
                                 .arg(canInterfaceEdit_->text().trimmed()));
      }
    }

    if (probeNetwork()) {
      networkConnected_ = true;
      setNetworkStatus(true, "CONNECTED");
      connectButton_->setText("Disconnect Network");
    } else {
      networkConnected_ = false;
      setNetworkStatus(false, "FAILED");
      connectButton_->setChecked(false);
      connectButton_->setText("Connect Network");
      autoSendTimer_->stop();
    }
  } else {
    networkConnected_ = false;
    setNetworkStatus(false, "DISCONNECTED");
    connectButton_->setText("Connect Network");
    autoSendTimer_->stop();
    if (tcpSocket_->state() != QAbstractSocket::UnconnectedState) {
      tcpSocket_->disconnectFromHost();
    }
    closeCanSocket();
  }
}

void MotorControlWindow::onAutoSendTick() {
  if (!networkConnected_ || !probeNetwork()) {
    networkConnected_ = false;
    setNetworkStatus(false, "FAILED");
    connectButton_->setChecked(false);
    connectButton_->setText("Connect Network");
    autoSendTimer_->stop();
    return;
  }
  sendCurrentFrame();
}

void MotorControlWindow::onNetworkCheck() {
  if (!networkConnected_) {
    return;
  }
  if (!probeNetwork()) {
    networkConnected_ = false;
    setNetworkStatus(false, "FAILED");
    connectButton_->setChecked(false);
    connectButton_->setText("Connect Network");
    autoSendTimer_->stop();
  }
}

} // namespace encos
