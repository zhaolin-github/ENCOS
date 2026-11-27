#include "motor_control_window.h"

namespace encos {

void MotorControlWindow::onSaveFeedbackClicked() {
  const QString fileName = QFileDialog::getSaveFileName(
      this, "Save feedback log", "motor_feedback.txt",
      "Text files (*.txt);;CSV files (*.csv);;All files (*.*)");
  if (fileName.isEmpty()) {
    return;
  }

  QFile file(fileName);
  if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
    QMessageBox::critical(this, "Save failed",
                          "Unable to open file for writing.");
    return;
  }

  QTextStream out(&file);
  for (int row = 0; row < feedbackTable_->rowCount(); ++row) {
    QString line;
    for (int col = 0; col < feedbackTable_->columnCount(); ++col) {
      line += feedbackTable_->item(row, col)
                  ? feedbackTable_->item(row, col)->text()
                  : "";
      if (col + 1 < feedbackTable_->columnCount()) {
        line += ",";
      }
    }
    out << line << '\n';
  }

  QMessageBox::information(this, "Saved", "Feedback log saved successfully.");
}

void MotorControlWindow::setTelemetryReceiveStatus(const QString &text,
                                                   bool connected) {
  telemetryReceiveStatusLabel_->setText(text);
  telemetryReceiveStatusLabel_->setStyleSheet(
      connected ? "QLabel { color: #167447; font-weight: bold; }"
                : "QLabel { color: #687780; font-weight: bold; }");
}

void MotorControlWindow::updateTelemetryChart() {
  if (!telemetryChart_ || !telemetryChartSeriesCombo_) {
    return;
  }
  const QString id = telemetryChartSeriesCombo_->currentData().toString();
  telemetryChart_->setSeries(
      telemetryNameById_.value(id), telemetryMeasureById_.value(id),
      telemetryHistory_.value(id), QDateTime::currentDateTime());
}

void MotorControlWindow::refreshHexByteEditorsForRow(int row) {
  if (!motorMatrix_ || row < 0 || row >= motorMatrix_->rowCount()) {
    return;
  }

  const int payloadLen = motorList_[row].rawDataLen;
  for (int byteIndex = 0; byteIndex < 8; ++byteIndex) {
    const int col = 4 + byteIndex;
    const bool visible = (byteIndex < payloadLen);
    motorMatrix_->setColumnHidden(col, !visible);

    auto *item = motorMatrix_->item(row, col);
    if (!item) {
      item = new QTableWidgetItem();
      item->setTextAlignment(Qt::AlignCenter);
      motorMatrix_->setItem(row, col, item);
    }

    if (visible) {
      item->setText(formatHexByte(motorList_[row].rawData[byteIndex]));
      item->setFlags(Qt::ItemIsSelectable | Qt::ItemIsEnabled |
                     Qt::ItemIsEditable);
    } else {
      item->setText("00");
      item->setFlags(Qt::NoItemFlags);
    }
  }
}

void MotorControlWindow::buildMotorControlMatrix() {
  if (!motorMatrix_) {
    return;
  }

  const QStringList headers = {"Select", "Motor", "CAN ID", "Command",
                               "D1",     "D2",    "D3",     "D4",
                               "D5",     "D6",    "D7",     "D8"};
  motorMatrix_->setRowCount(8);
  motorMatrix_->setColumnCount(static_cast<int>(headers.size()));
  motorMatrix_->setHorizontalHeaderLabels(headers);
  motorMatrix_->setAlternatingRowColors(true);
  motorMatrix_->setMinimumHeight(260);
  motorMatrix_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
  motorMatrix_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
  motorMatrix_->verticalHeader()->setVisible(false);

  connect(motorMatrix_, &QTableWidget::itemChanged, this,
          [this](QTableWidgetItem *item) {
            if (!item || !frameText_) {
              return;
            }
            const int col = item->column();
            if (col < 4 || col > 11) {
              return;
            }
            const int row = item->row();
            if (row < 0 || row >= motorList_.size()) {
              return;
            }

            const int byteIndex = col - 4;
            const QString text = item->text().trimmed().toUpper();
            if (text.isEmpty()) {
              item->setText("00");
              return;
            }

            bool ok = false;
            const uint value = text.toUInt(&ok, 16);
            if (!ok || text.size() > 2) {
              item->setText(formatHexByte(motorList_[row].rawData[byteIndex]));
              return;
            }

            motorList_[row].rawData[byteIndex] = static_cast<uint8_t>(value);
            motorList_[row].rawPayloadManual = true;
            item->setText(formatHexByte(motorList_[row].rawData[byteIndex]));
            updateFramePreview();
          });

  for (int i = 0; i < 8; ++i) {
    auto *enableBox = new QCheckBox(this);
    enableBox->setChecked(motorList_[i].enabled);
    enableBox->setToolTip(QString("Enable motor %1").arg(i + 1));
    connect(enableBox, &QCheckBox::toggled, this, [this, i](bool checked) {
      motorList_[i].enabled = checked;
      updateFramePreview();
    });
    motorMatrix_->setCellWidget(i, 0, enableBox);

    auto *motorLabel = new QLabel(QString("M%1").arg(i + 1), this);
    motorLabel->setAlignment(Qt::AlignCenter);
    motorMatrix_->setCellWidget(i, 1, motorLabel);

    auto *idLabel = new QLabel(QString::number(motorList_[i].id), this);
    idLabel->setAlignment(Qt::AlignCenter);
    motorMatrix_->setCellWidget(i, 2, idLabel);

    auto *cmd = new QComboBox(this);
    cmd->addItems({"spd", "pos", "cur", "tor", "stop", "set-pos", "set-id"});
    cmd->setCurrentText(motorList_[i].commandName);
    connect(cmd,
            QOverload<const QString &>::of(&QComboBox::currentIndexChanged),
            this, [this, i](const QString &name) {
              motorList_[i].commandName = name;
              applyDefaultRawData(motorList_[i]);
              refreshHexByteEditorsForRow(i);
              updateFramePreview();
            });
    motorMatrix_->setCellWidget(i, 3, cmd);

    for (int byteIndex = 0; byteIndex < 8; ++byteIndex) {
      auto *item = new QTableWidgetItem();
      item->setText(formatHexByte(motorList_[i].rawData[byteIndex]));
      item->setTextAlignment(Qt::AlignCenter);
      item->setFlags(item->flags() | Qt::ItemIsEditable);
      motorMatrix_->setItem(i, 4 + byteIndex, item);
    }

    applyDefaultRawData(motorList_[i]);
    refreshHexByteEditorsForRow(i);
  }
}

void MotorControlWindow::populateJsonInterfaces(QComboBox *combo) {
  combo->addItem("Auto (system route)", "");
  for (const QNetworkInterface &iface : QNetworkInterface::allInterfaces()) {
    if (!(iface.flags() & QNetworkInterface::IsUp) ||
        (iface.flags() & QNetworkInterface::IsLoopBack)) {
      continue;
    }
    for (const QNetworkAddressEntry &entry : iface.addressEntries()) {
      if (entry.ip().protocol() == QAbstractSocket::IPv4Protocol) {
        combo->addItem(QString("%1 (%2)").arg(iface.humanReadableName(),
                                              entry.ip().toString()),
                       entry.ip().toString());
      }
    }
  }
}

void MotorControlWindow::populateMulticastInterfaces(QComboBox *combo) {
  combo->addItem("Default interface", 0);
  for (const QNetworkInterface &iface : QNetworkInterface::allInterfaces()) {
    if (!(iface.flags() & QNetworkInterface::IsUp) ||
        (iface.flags() & QNetworkInterface::IsLoopBack)) {
      continue;
    }
    for (const QNetworkAddressEntry &entry : iface.addressEntries()) {
      if (entry.ip().protocol() == QAbstractSocket::IPv4Protocol) {
        combo->addItem(QString("%1 (%2)").arg(iface.humanReadableName(),
                                              entry.ip().toString()),
                       iface.index());
        break;
      }
    }
  }
}

void MotorControlWindow::buildUi() {
  auto *central = new QWidget(this);
  setCentralWidget(central);

  auto *rootLayout = new QHBoxLayout(central);

  auto *leftPanel = new QWidget(this);
  leftPanel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
  auto *leftLayout = new QVBoxLayout(leftPanel);

  auto *transportGroup = new QGroupBox("Transport Selection", this);
  auto *transportGroupLayout = new QVBoxLayout(transportGroup);
  transportCombo_ = new QComboBox(transportGroup);
  transportCombo_->addItem("UDP-CAN", static_cast<int>(TransportMode::UdpCan));
  transportCombo_->addItem("TCP-TCP", static_cast<int>(TransportMode::TcpTcp));
#ifdef Q_OS_LINUX
  transportCombo_->addItem("SocketCAN",
                           static_cast<int>(TransportMode::CanSocketCan));
#endif
  transportCombo_->hide();
  auto *transportTabs = new QTabWidget(transportGroup);
#ifdef Q_OS_LINUX
  auto *canTab = new QWidget(transportTabs);
  auto *canLayout = new QFormLayout(canTab);
  canInterfaceEdit_ = new QLineEdit("can0", canTab);
  canLayout->addRow("CAN iface:", canInterfaceEdit_);
  canBitrateEdit_ = new QLineEdit("500000", canTab);
  canBitrateEdit_->setPlaceholderText("500000");
  canBitrateSetButton_ = new QPushButton("Set", canTab);
  auto *canBitrateRow = new QWidget(canTab);
  auto *canBitrateLayout = new QHBoxLayout(canBitrateRow);
  canBitrateLayout->setContentsMargins(0, 0, 0, 0);
  canBitrateLayout->addWidget(canBitrateEdit_);
  canBitrateLayout->addWidget(canBitrateSetButton_);
  canLayout->addRow("CAN bitrate:", canBitrateRow);
  connect(canBitrateSetButton_, &QPushButton::clicked, this,
          &MotorControlWindow::onCanBitrateSetClicked);
  transportTabs->addTab(canTab, "SocketCAN");
#endif
  const auto addNetworkTab = [transportTabs](const QString &name,
                                             QLineEdit *&host, QSpinBox *&port,
                                             QComboBox *&iface) {
    auto *tab = new QWidget(transportTabs);
    auto *layout = new QFormLayout(tab);
    host = new QLineEdit("192.168.1.50", tab);
    port = new QSpinBox(tab);
    port->setRange(1, 65535);
    port->setValue(5000);
    iface = new QComboBox(tab);
    populateJsonInterfaces(iface);
    iface->setToolTip("Local IPv4 source for this transport");
    layout->addRow("Target IP:", host);
    layout->addRow("Port:", port);
    layout->addRow("Outgoing interface:", iface);
    transportTabs->addTab(tab, name);
  };
  addNetworkTab("TCP-TCP", tcpHostEdit_, tcpPortEdit_, tcpInterfaceCombo_);
  addNetworkTab("UDP-CAN", hostEdit_, portEdit_, motorInterfaceCombo_);
  transportGroupLayout->addWidget(transportTabs);
  auto *transportLayout = new QFormLayout();
  transportGroupLayout->addLayout(transportLayout);
  transportCombo_->setCurrentText(
      transportTabs->tabText(transportTabs->currentIndex()));
  connect(transportTabs, &QTabWidget::currentChanged, this,
          [this, transportTabs](int index) {
            if (networkConnected_) {
              connectButton_->setChecked(false);
              onNetworkToggleClicked();
            }
            setConnectionStatus(false, "DISCONNECTED");
            transportCombo_->setCurrentText(transportTabs->tabText(index));
            updateFramePreview();
          });

  localIpLabel_ = new QLabel("Local IP: unknown", this);
  connectionStatusLabel_ = new QLabel("DISCONNECTED", this);
  connectionStatusLabel_->setAlignment(Qt::AlignCenter);
  connectionStatusLabel_->setFixedWidth(120);
  setConnectionStatus(false, "DISCONNECTED");
  transportLayout->addRow("Local IP:", localIpLabel_);
  transportLayout->addRow("Status:", connectionStatusLabel_);

  networkStatusLabel_ = new QLabel("NET: OFF", this);
  networkStatusLabel_->setAlignment(Qt::AlignCenter);
  networkStatusLabel_->setFixedWidth(120);
  setNetworkStatus(false, "NET: OFF");
  transportLayout->addRow("Net status:", networkStatusLabel_);

  connectButton_ = new QPushButton("Connect Network", this);
  connectButton_->setCheckable(true);
  transportLayout->addRow("Net:", connectButton_);
  connect(connectButton_, &QPushButton::clicked, this,
          &MotorControlWindow::onNetworkToggleClicked);

  auto *fullScreenButton = new QPushButton("Full Screen", this);
  transportLayout->addRow("View:", fullScreenButton);
  connect(fullScreenButton, &QPushButton::clicked, this,
          [this, fullScreenButton]() {
            if (isFullScreen()) {
              showNormal();
              fullScreenButton->setText("Full Screen");
            } else {
              showFullScreen();
              fullScreenButton->setText("Exit Full Screen");
            }
          });

  sendRateLabel_ = new QLabel("Send rate: 10 ms (100 Hz)", this);
  sendRateEdit_ = new QSpinBox(this);
  sendRateEdit_->setRange(10, 1000);
  sendRateEdit_->setSingleStep(10);
  sendRateEdit_->setValue(10);
  sendRateSetButton_ = new QPushButton("Set", this);
  auto *sendRateRow = new QWidget(this);
  auto *sendRateRowLayout = new QHBoxLayout(sendRateRow);
  sendRateRowLayout->setContentsMargins(0, 0, 0, 0);
  sendRateRowLayout->addWidget(sendRateEdit_);
  sendRateRowLayout->addWidget(sendRateSetButton_);
  transportLayout->addRow(sendRateLabel_, sendRateRow);
  connect(sendRateEdit_, QOverload<int>::of(&QSpinBox::valueChanged), this,
          &MotorControlWindow::onSendRateChanged);
  connect(sendRateSetButton_, &QPushButton::clicked, this,
          &MotorControlWindow::onSendRateSetClicked);
  initialBearingEdit_ = new QDoubleSpinBox(this);
  initialBearingEdit_->setRange(0.0, 359.999);
  initialBearingEdit_->setDecimals(3);
  initialBearingEdit_->setSuffix(" °");
  initialBearingEdit_->setToolTip(
      "Compass bearing of rover forward at the odometry origin: 0° north, "
      "90° east, clockwise positive");
  transportLayout->addRow("Initial bearing (north=0°):", initialBearingEdit_);
  const std::array<QString, 3> delayLabels = {
      "Earth to Moon delay (t1):", "Rover frame execution (t2):",
      "Moon to Earth delay (t3):"};
  for (size_t i = 0; i < delayEdits_.size(); ++i) {
    auto *edit = new QDoubleSpinBox(this);
    edit->setRange(0.0, 600.0);
    edit->setDecimals(3);
    edit->setSingleStep(0.1);
    edit->setSuffix(" s");
    edit->setValue(0.0);
    delayEdits_[i] = edit;
    transportLayout->addRow(delayLabels[i], edit);
  }

  auto *commandToggle = new QToolButton(leftPanel);
  commandToggle->setText("Per-Motor Command Matrix");
  commandToggle->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
  commandToggle->setArrowType(Qt::RightArrow);
  commandToggle->setCheckable(true);
  commandToggle->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
  auto *commandGroup = new QWidget(leftPanel);
  auto *commandLayout = new QVBoxLayout(commandGroup);
  commandLayout->setContentsMargins(0, 0, 0, 0);
  auto *matrixPanel = new QWidget(commandGroup);
  auto *matrixLayout = new QVBoxLayout(matrixPanel);
  matrixLayout->setContentsMargins(0, 0, 0, 0);
  motorMatrix_ = new QTableWidget(this);
  buildMotorControlMatrix();
  commandLayout->addWidget(commandToggle);
  matrixLayout->addWidget(motorMatrix_);

  auto *matrixButtons = new QWidget(this);
  auto *matrixButtonLayout = new QHBoxLayout(matrixButtons);
  auto *selectAllButton = new QPushButton("Select All", this);
  auto *clearAllButton = new QPushButton("Clear All", this);
  matrixButtonLayout->addWidget(selectAllButton);
  matrixButtonLayout->addWidget(clearAllButton);
  connect(selectAllButton, &QPushButton::clicked, this,
          &MotorControlWindow::onSelectAllClicked);
  connect(clearAllButton, &QPushButton::clicked, this,
          &MotorControlWindow::onClearAllClicked);
  matrixLayout->addWidget(matrixButtons);
  commandLayout->addWidget(matrixPanel);
  matrixPanel->hide();
  connect(commandToggle, &QToolButton::toggled, matrixPanel,
          [matrixPanel, commandToggle](bool expanded) {
            matrixPanel->setVisible(expanded);
            commandToggle->setArrowType(expanded ? Qt::DownArrow
                                                 : Qt::RightArrow);
          });

  auto *directionControls = new QWidget(this);
  auto *directionLayout = new QHBoxLayout(directionControls);
  auto *positionGrid = new QGridLayout();
  const auto createPositionEditor = [this](int canId, QDoubleSpinBox *&editor) {
    auto *field = new QWidget(this);
    auto *fieldLayout = new QHBoxLayout(field);
    fieldLayout->setContentsMargins(0, 0, 0, 0);
    fieldLayout->addWidget(
        new QLabel(QString("CAN %1 POS:").arg(canId), field));
    editor = new QDoubleSpinBox(field);
    editor->setRange(-100000.0, 100000.0);
    editor->setDecimals(3);
    editor->setSingleStep(0.1);
    fieldLayout->addWidget(editor);
    return field;
  };
  positionGrid->addWidget(createPositionEditor(8, positionCan8Edit_), 0, 0);
  positionGrid->addWidget(createPositionEditor(2, positionCan2Edit_), 0, 1);
  positionGrid->addWidget(createPositionEditor(6, positionCan6Edit_), 1, 0);
  positionGrid->addWidget(createPositionEditor(4, positionCan4Edit_), 1, 1);
  directionLayout->addLayout(positionGrid, 1);

  auto *positionSettings = new QWidget(directionControls);
  auto *positionSettingsLayout = new QVBoxLayout(positionSettings);
  positionSettingsLayout->setContentsMargins(0, 0, 0, 0);
  auto *positionSpeedField = new QWidget(positionSettings);
  auto *positionSpeedLayout = new QHBoxLayout(positionSpeedField);
  positionSpeedLayout->setContentsMargins(0, 0, 0, 0);
  positionSpeedLayout->addWidget(new QLabel("POS speed:", positionSpeedField));
  positionSpeedEdit_ = new QDoubleSpinBox(positionSpeedField);
  positionSpeedEdit_->setRange(0.0, 3276.7);
  positionSpeedEdit_->setDecimals(1);
  positionSpeedEdit_->setSingleStep(0.1);
  positionSpeedEdit_->setSuffix(" rpm");
  positionSpeedEdit_->setValue(10.0);
  positionSpeedEdit_->setToolTip(
      "Expected speed for CAN 2, 4, 6, 8 position commands");
  positionSpeedLayout->addWidget(positionSpeedEdit_);
  positionSettingsLayout->addWidget(positionSpeedField);

  auto *positionCurrentField = new QWidget(positionSettings);
  auto *positionCurrentLayout = new QHBoxLayout(positionCurrentField);
  positionCurrentLayout->setContentsMargins(0, 0, 0, 0);
  positionCurrentLayout->addWidget(
      new QLabel("POS current:", positionCurrentField));
  positionCurrentEdit_ = new QDoubleSpinBox(positionCurrentField);
  positionCurrentEdit_->setRange(0.0, 409.5);
  positionCurrentEdit_->setDecimals(1);
  positionCurrentEdit_->setSingleStep(0.1);
  positionCurrentEdit_->setSuffix(" A");
  positionCurrentEdit_->setValue(10.0);
  positionCurrentEdit_->setToolTip(
      "Current threshold for CAN 2, 4, 6, 8 position commands");
  positionCurrentLayout->addWidget(positionCurrentEdit_);
  positionSettingsLayout->addWidget(positionCurrentField);
  directionLayout->addWidget(positionSettings);

  auto *setDirectionButton = new QPushButton("Set Direction", this);
  directionLayout->addWidget(setDirectionButton);
  connect(setDirectionButton, &QPushButton::clicked, this,
          &MotorControlWindow::onSetDirectionClicked);
  commandLayout->addWidget(directionControls);

  auto *speedControls = new QWidget(this);
  auto *speedLayout = new QVBoxLayout(speedControls);
  auto *speedRowLayout = new QHBoxLayout();
  auto *speedGrid = new QGridLayout();
  const auto createSpeedEditor = [this](int canId, QDoubleSpinBox *&editor) {
    auto *field = new QWidget(this);
    auto *fieldLayout = new QHBoxLayout(field);
    fieldLayout->setContentsMargins(0, 0, 0, 0);
    fieldLayout->addWidget(
        new QLabel(QString("CAN %1 speed:").arg(canId), field));
    editor = new QDoubleSpinBox(field);
    editor->setRange(-100000.0, 100000.0);
    editor->setDecimals(3);
    editor->setSingleStep(0.1);
    fieldLayout->addWidget(editor);
    return field;
  };
  speedGrid->addWidget(createSpeedEditor(7, speedCan7Edit_), 0, 0);
  speedGrid->addWidget(createSpeedEditor(1, speedCan1Edit_), 0, 1);
  speedGrid->addWidget(createSpeedEditor(5, speedCan5Edit_), 1, 0);
  speedGrid->addWidget(createSpeedEditor(3, speedCan3Edit_), 1, 1);
  speedRowLayout->addLayout(speedGrid, 1);

  auto *speedCurrentField = new QWidget(speedControls);
  auto *speedCurrentLayout = new QHBoxLayout(speedCurrentField);
  speedCurrentLayout->setContentsMargins(0, 0, 0, 0);
  speedCurrentLayout->addWidget(
      new QLabel("Speed current:", speedCurrentField));
  speedCurrentEdit_ = new QDoubleSpinBox(speedCurrentField);
  speedCurrentEdit_->setRange(0.0, 409.5);
  speedCurrentEdit_->setDecimals(1);
  speedCurrentEdit_->setSingleStep(0.1);
  speedCurrentEdit_->setSuffix(" A");
  speedCurrentEdit_->setValue(10.0);
  speedCurrentEdit_->setToolTip(
      "Current threshold for CAN 1, 3, 5, 7 speed commands");
  speedCurrentLayout->addWidget(speedCurrentEdit_);
  speedRowLayout->addWidget(speedCurrentField);

  auto *setSpeedButton = new QPushButton("Set Speed", this);
  speedRowLayout->addWidget(setSpeedButton);
  connect(setSpeedButton, &QPushButton::clicked, this,
          &MotorControlWindow::onSetSpeedClicked);
  speedLayout->addLayout(speedRowLayout);

  auto *calibrationDirectionLayout = new QHBoxLayout();

  calibrationButton_ = new QToolButton(speedControls);
  calibrationButton_->setText("Calibration");
  calibrationButton_->setFixedSize(86, 38);
  calibrationButton_->setToolTip(
      "Read current speed from CAN 1/3/5/7 and position from CAN 2/4/6/8");
  calibrationDirectionLayout->addWidget(calibrationButton_, 1, Qt::AlignCenter);
  connect(calibrationButton_, &QToolButton::clicked, this,
          &MotorControlWindow::onCalibrationClicked);

  auto *dpad = new QWidget(this);
  auto *dpadLayout = new QGridLayout(dpad);
  dpadLayout->setContentsMargins(4, 0, 4, 0);
  dpadLayout->setSpacing(2);
  const auto createArrowButton = [dpad](Qt::ArrowType direction,
                                        const QString &name, Qt::Key key) {
    auto *button = new QToolButton(dpad);
    button->setArrowType(direction);
    button->setFixedSize(38, 38);
    const QKeySequence keySequence(key);
    button->setToolTip(name);
    button->setAccessibleName(name);

    auto *shortcut = new QShortcut(keySequence, button);
    shortcut->setContext(Qt::WindowShortcut);
    shortcut->setAutoRepeat(false);
    shortcut->setEnabled(!isArrowKeyEditingWidget(QApplication::focusWidget()));
    connect(qApp, &QApplication::focusChanged, shortcut,
            [shortcut](QWidget *, QWidget *focused) {
              shortcut->setEnabled(!isArrowKeyEditingWidget(focused));
            });
    connect(shortcut, &QShortcut::activated, button, &QToolButton::click);
    return button;
  };
  auto *arrowUpButton = createArrowButton(Qt::UpArrow, "Up", Qt::Key_Up);
  auto *arrowDownButton =
      createArrowButton(Qt::DownArrow, "Down", Qt::Key_Down);
  auto *arrowLeftButton =
      createArrowButton(Qt::LeftArrow, "Left", Qt::Key_Left);
  auto *arrowRightButton =
      createArrowButton(Qt::RightArrow, "Right", Qt::Key_Right);
  dpadLayout->addWidget(arrowUpButton, 0, 1);
  dpadLayout->addWidget(arrowLeftButton, 1, 0);
  dpadLayout->addWidget(arrowRightButton, 1, 2);
  dpadLayout->addWidget(arrowDownButton, 2, 1);
  calibrationDirectionLayout->addWidget(dpad, 1, Qt::AlignCenter);
  auto *emergencyStopButton = new QPushButton("Emergency Stop", speedControls);
  emergencyStopButton->setMinimumHeight(38);
  emergencyStopButton->setToolTip("Set all eight motors to the stop command");
  emergencyStopButton->setStyleSheet(
      "QPushButton { background-color: #d32f2f; color: white; font-weight: "
      "bold; "
      "border: 1px solid #a80000; border-radius: 4px; padding: 6px 12px; }"
      "QPushButton:hover { background-color: #e53935; }"
      "QPushButton:pressed { background-color: #b71c1c; }");
  calibrationDirectionLayout->addWidget(emergencyStopButton, 1,
                                        Qt::AlignCenter);
  speedLayout->addLayout(calibrationDirectionLayout);
  connect(arrowUpButton, &QToolButton::clicked, this,
          &MotorControlWindow::onArrowUpClicked);
  connect(arrowDownButton, &QToolButton::clicked, this,
          &MotorControlWindow::onArrowDownClicked);
  connect(arrowLeftButton, &QToolButton::clicked, this,
          &MotorControlWindow::onArrowLeftClicked);
  connect(arrowRightButton, &QToolButton::clicked, this,
          &MotorControlWindow::onArrowRightClicked);
  connect(emergencyStopButton, &QPushButton::clicked, this,
          &MotorControlWindow::onStopClicked);
  commandLayout->addWidget(speedControls);

  auto *sendControls = new QWidget(this);
  auto *sendControlsLayout = new QHBoxLayout(sendControls);
  sendControlsLayout->setContentsMargins(0, 0, 0, 0);
  sendButton_ = new QPushButton("Send Enabled Motors", sendControls);
  auto *stopSendingButton = new QPushButton("Stop Sending", sendControls);
  stopSendingButton->setToolTip("Stop periodic motor data transmission without "
                                "disconnecting the network");
  sendControlsLayout->addWidget(sendButton_);
  sendControlsLayout->addWidget(stopSendingButton);
  saveButton_ = new QPushButton("Save feedback log", this);
  leftLayout->addWidget(transportGroup);
  leftLayout->addWidget(commandGroup);
  leftLayout->addWidget(sendControls);
  leftLayout->addWidget(saveButton_);
  leftLayout->addStretch();

  connect(sendButton_, &QPushButton::clicked, this,
          &MotorControlWindow::onSendClicked);
  connect(stopSendingButton, &QPushButton::clicked, this,
          &MotorControlWindow::onStopSendingClicked);
  connect(saveButton_, &QPushButton::clicked, this,
          &MotorControlWindow::onSaveFeedbackClicked);

  rightPanel_ = new QWidget(this);
  rightPanel_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
  auto *rightLayout = new QVBoxLayout(rightPanel_);

  auto *frameGroup = new QGroupBox("Command and Telemetry", this);
  auto *frameLayout = new QVBoxLayout(frameGroup);
  auto *jsonCommandGroup =
      new QGroupBox("JSON CMD (25 command entries)", frameGroup);
  auto *jsonCommandLayout = new QVBoxLayout(jsonCommandGroup);
  auto *jsonControls = new QHBoxLayout();
  jsonHostEdit_ = new QLineEdit("229.26.100.21", frameGroup);
  jsonHostEdit_->setToolTip("IPv4 multicast destination");
  jsonPortEdit_ = new QSpinBox(frameGroup);
  jsonPortEdit_->setRange(1, 65535);
  jsonPortEdit_->setValue(5010);
  jsonDurationEdit_ = new QDoubleSpinBox(frameGroup);
  jsonDurationEdit_->setRange(0.0, 86400.0);
  jsonDurationEdit_->setDecimals(1);
  jsonDurationEdit_->setSuffix(" s");
  jsonDurationEdit_->setToolTip("0 sends continuously until stopped");
  jsonRateEdit_ = new QComboBox(frameGroup);
  for (int hz : {1, 5, 10, 20}) {
    jsonRateEdit_->addItem(QString("%1 Hz").arg(hz), hz);
  }
  jsonRateEdit_->setCurrentIndex(2);
  jsonSendButton_ = new QPushButton("Start JSON CMD", frameGroup);
  jsonSendButton_->setCheckable(true);
  connect(jsonSendButton_, &QPushButton::clicked, this, [this](bool checked) {
    if (checked) {
      startJsonBroadcast();
    } else {
      stopJsonBroadcast();
    }
  });
  jsonControls->addWidget(new QLabel("Multicast IP:", frameGroup));
  jsonControls->addWidget(jsonHostEdit_, 2);
  jsonControls->addWidget(new QLabel("Port:", frameGroup));
  jsonControls->addWidget(jsonPortEdit_);
  jsonControls->addWidget(new QLabel("Frequency:", frameGroup));
  jsonControls->addWidget(jsonRateEdit_);
  jsonControls->addWidget(jsonSendButton_);
  jsonCommandLayout->addLayout(jsonControls);
  auto *jsonInterfaceControls = new QHBoxLayout();
  jsonInterfaceEdit_ = new QComboBox(frameGroup);
  populateJsonInterfaces(jsonInterfaceEdit_);
  jsonInterfaceControls->addWidget(new QLabel("指令执行时长:", frameGroup));
  jsonInterfaceControls->addWidget(jsonDurationEdit_);
  jsonInterfaceControls->addWidget(
      new QLabel("Outgoing interface:", frameGroup));
  jsonInterfaceControls->addWidget(jsonInterfaceEdit_, 1);
  jsonCommandLayout->addLayout(jsonInterfaceControls);

  auto *telemetryGroup =
      new QGroupBox("JSON TELE (20 telemetry entries)", frameGroup);
  auto *telemetryLayout = new QVBoxLayout(telemetryGroup);
  auto *telemetryControls = new QHBoxLayout();
  telemetryHostEdit_ = new QLineEdit("229.26.100.21", telemetryGroup);
  telemetryHostEdit_->setToolTip("IPv4 multicast destination");
  telemetryPortEdit_ = new QSpinBox(telemetryGroup);
  telemetryPortEdit_->setRange(1, 65535);
  telemetryPortEdit_->setValue(5011);
  telemetryRateEdit_ = new QComboBox(telemetryGroup);
  for (int hz : {1, 5, 10, 20}) {
    telemetryRateEdit_->addItem(QString("%1 Hz").arg(hz), hz);
  }
  telemetryRateEdit_->setCurrentIndex(2);
  telemetrySendButton_ = new QPushButton("Start JSON TELE", telemetryGroup);
  telemetrySendButton_->setCheckable(true);
  connect(telemetrySendButton_, &QPushButton::clicked, this,
          [this](bool checked) {
            if (checked) {
              startTelemetryBroadcast();
            } else {
              stopTelemetryBroadcast();
            }
          });
  telemetryControls->addWidget(new QLabel("Multicast IP:", telemetryGroup));
  telemetryControls->addWidget(telemetryHostEdit_, 2);
  telemetryControls->addWidget(new QLabel("Port:", telemetryGroup));
  telemetryControls->addWidget(telemetryPortEdit_);
  telemetryControls->addWidget(new QLabel("Frequency:", telemetryGroup));
  telemetryControls->addWidget(telemetryRateEdit_);
  telemetryControls->addWidget(telemetrySendButton_);
  telemetryLayout->addLayout(telemetryControls);
  auto *telemetryInterfaceControls = new QHBoxLayout();
  telemetryInterfaceEdit_ = new QComboBox(telemetryGroup);
  populateJsonInterfaces(telemetryInterfaceEdit_);
  telemetryInterfaceControls->addWidget(
      new QLabel("Outgoing interface:", telemetryGroup));
  telemetryInterfaceControls->addWidget(telemetryInterfaceEdit_, 1);
  telemetryLayout->addLayout(telemetryInterfaceControls);
  frameLayout->addWidget(jsonCommandGroup);
  frameLayout->addWidget(telemetryGroup);

  auto *dataTabs = new QTabWidget(frameGroup);
  auto *telemetryReceiverPanel = new QWidget(dataTabs);
  auto *telemetryReceiverLayout = new QVBoxLayout(telemetryReceiverPanel);
  auto *telemetryReceiveControls = new QHBoxLayout();
  telemetryReceiveHostEdit_ =
      new QLineEdit("229.26.100.21", telemetryReceiverPanel);
  telemetryReceiveHostEdit_->setToolTip(
      "IPv4 multicast group carrying JSON TELE");
  telemetryReceivePortEdit_ = new QSpinBox(telemetryReceiverPanel);
  telemetryReceivePortEdit_->setRange(1, 65535);
  telemetryReceivePortEdit_->setValue(5011);
  telemetryReceiveInterfaceCombo_ = new QComboBox(telemetryReceiverPanel);
  populateMulticastInterfaces(telemetryReceiveInterfaceCombo_);
  telemetryReceiveButton_ =
      new QPushButton("Join multicast", telemetryReceiverPanel);
  telemetryReceiveButton_->setCheckable(true);
  telemetryReceiveStatusLabel_ =
      new QLabel("NOT JOINED", telemetryReceiverPanel);
  connect(telemetryReceiveButton_, &QPushButton::clicked, this,
          [this](bool checked) {
            if (checked) {
              startTelemetryReceive();
            } else {
              stopTelemetryReceive();
            }
          });
  telemetryReceiveControls->addWidget(
      new QLabel("Multicast IP:", telemetryReceiverPanel));
  telemetryReceiveControls->addWidget(telemetryReceiveHostEdit_, 2);
  telemetryReceiveControls->addWidget(
      new QLabel("Port:", telemetryReceiverPanel));
  telemetryReceiveControls->addWidget(telemetryReceivePortEdit_);
  telemetryReceiveControls->addWidget(
      new QLabel("Interface:", telemetryReceiverPanel));
  telemetryReceiveControls->addWidget(telemetryReceiveInterfaceCombo_, 2);
  telemetryReceiveControls->addWidget(telemetryReceiveButton_);
  telemetryReceiverLayout->addLayout(telemetryReceiveControls);
  telemetryReceiverLayout->addWidget(telemetryReceiveStatusLabel_);
  telemetrySaveButton_ =
      new QPushButton("Save to file", telemetryReceiverPanel);
  telemetrySaveButton_->setCheckable(true);
  telemetrySaveButton_->setEnabled(false);
  connect(telemetrySaveButton_, &QPushButton::toggled, this,
          [this](bool saving) {
            telemetrySaveButton_->setText(saving ? "Saving" : "Save to file");
            telemetrySaveButton_->setStyleSheet(
                saving ? "background-color: #1677c7; color: white;" : "");
            if (saving) {
              telemetryLogFolder_.clear();
              telemetryLogFilePath_.clear();
              telemetryLogFileStarted_ = QDateTime();
              telemetryLogStatusLabel_->setText(
                  "Log: waiting for valid JSON TELE data");
            }
          });
  telemetryLogStatusLabel_ = new QLabel("Log: waiting for valid JSON TELE data",
                                        telemetryReceiverPanel);
  telemetryLogStatusLabel_->setWordWrap(true);
  telemetryLogStatusLabel_->setTextInteractionFlags(Qt::TextSelectableByMouse);
  auto *telemetryLogControls = new QHBoxLayout();
  telemetryLogControls->addWidget(telemetrySaveButton_);
  telemetryLogControls->addWidget(telemetryLogStatusLabel_, 1);
  telemetryReceiverLayout->addLayout(telemetryLogControls);

  auto *chartSelection = new QHBoxLayout();
  chartSelection->addWidget(
      new QLabel("Chart telemetry:", telemetryReceiverPanel));
  telemetryChartSeriesCombo_ = new QComboBox(telemetryReceiverPanel);
  chartSelection->addWidget(telemetryChartSeriesCombo_, 1);
  telemetryReceiverLayout->addLayout(chartSelection);
  telemetryChart_ = new TelemetryChartWidget(telemetryReceiverPanel);
  telemetryReceiverLayout->addWidget(telemetryChart_, 2);

  telemetryReceiveTable_ = new QTableWidget(0, 4, telemetryReceiverPanel);
  telemetryReceiveTable_->setHorizontalHeaderLabels(
      {"receiverTime", "satelliteTime", "name", "value"});
  telemetryReceiveTable_->horizontalHeader()->setSectionResizeMode(
      QHeaderView::ResizeToContents);
  telemetryReceiveTable_->horizontalHeader()->setSectionResizeMode(
      2, QHeaderView::Stretch);
  telemetryReceiveTable_->verticalHeader()->setVisible(false);
  telemetryReceiveTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
  telemetryReceiverLayout->addWidget(telemetryReceiveTable_, 2);
  connect(telemetryChartSeriesCombo_,
          QOverload<int>::of(&QComboBox::currentIndexChanged), this,
          &MotorControlWindow::updateTelemetryChart);

  auto *feedbackGroup =
      new QGroupBox("8 Motor Feedback Data (1s refresh)", dataTabs);
  auto *feedbackLayout = new QVBoxLayout(feedbackGroup);
  feedbackTable_ = new QTableWidget(8, 9, feedbackGroup);
  feedbackTable_->setHorizontalHeaderLabels(
      {"Motor", "CAN ACK (hex)", "Status", "Position (rad)", "Speed (rad/s)",
       "Current (A)", "Motor (C)", "MOS (C)", "Last RX"});
  feedbackTable_->horizontalHeader()->setSectionResizeMode(
      QHeaderView::ResizeToContents);
  feedbackTable_->horizontalHeader()->setSectionResizeMode(
      1, QHeaderView::Stretch);
  feedbackTable_->verticalHeader()->setVisible(false);
  feedbackLayout->addWidget(feedbackTable_);

  frameText_ = new QTextEdit(dataTabs);
  frameText_->setReadOnly(true);
  frameText_->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
  dataTabs->addTab(frameText_, "Frame Preview (0.5s refresh)");
  dataTabs->addTab(feedbackGroup, "8 Motor Feedback Data");
  dataTabs->addTab(telemetryReceiverPanel, "Multicast receiver");
  frameLayout->addWidget(dataTabs, 1);

  rightLayout->addWidget(frameGroup);

  auto *leftScrollArea = new QScrollArea(central);
  leftScrollArea->setWidgetResizable(true);
  leftScrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
  leftScrollArea->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
  leftScrollArea->setFrameShape(QFrame::NoFrame);
  leftScrollArea->setWidget(leftPanel);

  auto *rightScrollArea = new QScrollArea(central);
  rightScrollArea->setWidgetResizable(true);
  rightScrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
  rightScrollArea->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
  rightScrollArea->setFrameShape(QFrame::NoFrame);
  rightScrollArea->setWidget(rightPanel_);

  rootLayout->addWidget(leftScrollArea, 1);
  rootLayout->addWidget(rightScrollArea, 1);
}

void MotorControlWindow::updateFramePreview() {
  if (!frameText_) {
    return;
  }

  QByteArray currentFrame;

  for (const auto &motor : motorList_) {
    if (!motor.enabled) {
      continue;
    }
    const QByteArray packetBytes =
        buildMotorPacketBytes(motor, motor.commandName, motor.param1,
                              motor.param2, motor.param3, motor.param4);
    currentFrame.append(packetBytes);
  }

  frameText_->clear();
  frameText_->append(
      QString("Transport: %1\n").arg(transportCombo_->currentText()));
  frameText_->append("Selected motors:\n");
  for (const auto &motor : motorList_) {
    if (motor.enabled) {
      frameText_->append(QString("  M%1 -> %2 p1=%3 p2=%4 p3=%5 p4=%6\n")
                             .arg(motor.id)
                             .arg(motor.commandName)
                             .arg(motor.param1)
                             .arg(motor.param2)
                             .arg(motor.param3)
                             .arg(motor.param4));
    }
  }
  frameText_->append("\n");

  if (currentFrame.isEmpty()) {
    frameText_->append("No enabled motors.");
  } else {
    const int bytesPerFrame = static_cast<int>(sizeof(MotorPackMsg));
    for (int i = 0; i < currentFrame.size(); i += bytesPerFrame) {
      const QByteArray slice = currentFrame.mid(i, bytesPerFrame);
      frameText_->append(packetToText(slice));
    }
  }
}

void MotorControlWindow::updateFeedbackTable() {
  feedbackTable_->setRowCount(8);

  const QDateTime now = QDateTime::currentDateTime();

  for (int i = 0; i < 8; ++i) {
    QStringList values = {
        QString("M%1").arg(i + 1),
        QString("0x%1 [--]").arg(i + 1, 3, 16, QChar('0')).toUpper(),
        "WAITING",
        "-",
        "-",
        "-",
        "-",
        "-",
        "-"};
    const MotorFeedbackState &state = feedbackStates_[static_cast<size_t>(i)];
    if (state.received) {
      const qint64 ageMs = state.receivedAt.msecsTo(now);
      QString status;
      if (state.decoded.error != 0) {
        status = QString("ERR %1").arg(state.decoded.error);
      } else if (ageMs > 2000) {
        status = QString("STALE %1s")
                     .arg(static_cast<double>(ageMs) / 1000.0, 0, 'f', 1);
      } else {
        status = "OK";
      }

      values = QStringList{
          QString("M%1").arg(i + 1),
          feedbackFrameToText(state.packet),
          status,
          QString::number(state.decoded.position_rad, 'f', 4),
          QString::number(state.decoded.speed_rad_s, 'f', 4),
          QString::number(state.decoded.current_a, 'f', 4),
          QString::number(state.decoded.motor_temperature_c, 'f', 1),
          QString::number(state.decoded.mos_temperature_c, 'f', 1),
          state.receivedAt.toString("hh:mm:ss.zzz")};
    }

    for (int column = 0; column < values.size(); ++column) {
      if (!feedbackTable_->item(i, column)) {
        feedbackTable_->setItem(i, column, new QTableWidgetItem());
      }
      feedbackTable_->item(i, column)->setText(values[column]);
    }
  }
}

void MotorControlWindow::refreshLocalAddressInfo() {
  QStringList ips;
  for (const QNetworkInterface &iface : QNetworkInterface::allInterfaces()) {
    if (((iface.flags() & QNetworkInterface::IsUp) == 0) ||
        ((iface.flags() & QNetworkInterface::IsLoopBack) != 0)) {
      continue;
    }
    for (const QNetworkAddressEntry &entry : iface.addressEntries()) {
      const QHostAddress addr = entry.ip();
      if (addr.protocol() == QAbstractSocket::IPv4Protocol && !addr.isNull()) {
        ips << addr.toString();
      }
    }
  }
  if (ips.isEmpty()) {
    localIpLabel_->setText("Local IP: none");
  } else {
    localIpLabel_->setText(QString("Local IP: %1").arg(ips.first()));
  }
}

void MotorControlWindow::setConnectionStatus(bool connected,
                                             const QString &text) {
  const QString style = connected
                            ? "QLabel { background-color: #2ecc71; color: "
                              "white; border-radius: 8px; padding: 3px 8px; }"
                            : "QLabel { background-color: #e74c3c; color: "
                              "white; border-radius: 8px; padding: 3px 8px; }";
  connectionStatusLabel_->setText(text);
  connectionStatusLabel_->setStyleSheet(style);
}

void MotorControlWindow::setNetworkStatus(bool connected, const QString &text) {
  const QString green = "QLabel { background-color: #2ecc71; color: white; "
                        "border-radius: 8px; padding: 3px 8px; }";
  const QString red = "QLabel { background-color: #e74c3c; color: white; "
                      "border-radius: 8px; padding: 3px 8px; }";
  networkStatusLabel_->setText(text);
  networkStatusLabel_->setStyleSheet(connected ? green : red);
}

void MotorControlWindow::applyMotorRowVisualState(int row,
                                                  const QString &state) {
  if (!motorMatrix_ || row < 0 || row >= motorMatrix_->rowCount()) {
    return;
  }

  const QStringList palette = {"#dfeeff", "#e6ffe6", "#fff0d9", "#ffe7e7",
                               "#f0e7ff", "#e0fff8", "#fff2d9", "#f7d8ff"};
  const QColor defaultColor = QColor("#f5f5f5");
  const QColor successColor = QColor(palette[row % palette.size()]);
  const QColor failColor = QColor("#ff7a7a");
  const QColor disabledColor = QColor("#e6e6e6");

  for (int col = 0; col < motorMatrix_->columnCount(); ++col) {
    auto *w = motorMatrix_->cellWidget(row, col);
    if (!w) {
      continue;
    }
    const bool enabled = motorList_[row].enabled;
    if (!enabled) {
      w->setStyleSheet(
          QString(
              "background-color:%1; color:#666666; border:1px solid #d9d9d9;")
              .arg(disabledColor.name()));
      continue;
    }
    if (state == "success") {
      w->setStyleSheet(
          QString("background-color:%1; color:black; border:1px solid #9ad7a0;")
              .arg(successColor.name()));
    } else if (state == "fail") {
      w->setStyleSheet(
          QString("background-color:%1; color:white; border:1px solid #d65a5a;")
              .arg(failColor.name()));
    } else {
      w->setStyleSheet(
          QString("background-color:%1; color:black; border:1px solid #dfe8f0;")
              .arg(defaultColor.name()));
    }
  }
}

} // namespace encos
