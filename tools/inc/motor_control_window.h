#pragma once

#include <QAbstractItemView>
#include <QAbstractSpinBox>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDateTime>
#include <QDir>
#include <QDoubleSpinBox>
#include <QElapsedTimer>
#include <QFile>
#include <QFileDialog>
#include <QFontDatabase>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHash>
#include <QHeaderView>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QMainWindow>
#include <QMessageBox>
#include <QNetworkDatagram>
#include <QNetworkInterface>
#include <QPainter>
#include <QPainterPath>
#include <QProcess>
#include <QPushButton>
#include <QScrollArea>
#include <QSettings>
#include <QShortcut>
#include <QSocketNotifier>
#include <QSpinBox>
#include <QStandardPaths>
#include <QTabWidget>
#include <QTableWidget>
#include <QTcpSocket>
#include <QTextEdit>
#include <QTimer>
#include <QToolButton>
#include <QUdpSocket>
#include <QVBoxLayout>
#include <QVariantMap>
#include <QVector>
#include <QWidget>
#include <QtMath>

#include <algorithm>
#include <array>
#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstring>
#ifdef Q_OS_LINUX
#include <linux/can.h>
#include <linux/can/raw.h>
#include <net/if.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

#include "telemetry_chart_widget.h"
#include "unit_transfer.h"

extern "C" {
#include "example_soem/motor_layer.h"
}

namespace encos {

bool isArrowKeyEditingWidget(const QWidget *focused);

struct MotorEntry {
  int id = 0;
  bool enabled = true;
  QString name;
  MotorModel model = MOTOR_MODEL_EC_A2806_P2;
  QString commandName = "spd";
  double param1 = 1.0;
  double param2 = 1.5;
  double param3 = 0.0;
  double param4 = 0.0;
  double target = 0.0;
  double speed = 0.0;
  double current = 0.0;
  double torque = 0.0;
  std::array<uint8_t, 8> rawData{};
  int rawDataLen = 2;
  bool rawPayloadManual = false;
};

struct MotorFeedbackState {
  MotorPackMsg packet{};
  MotorFeedback1 decoded{};
  QDateTime receivedAt;
  bool received = false;
};

constexpr uint8_t kFeedbackType1 = 1;

int commandDataLength(const QString &commandName);

QString formatHexByte(uint8_t value);

std::array<uint8_t, 8> encodePackedPosition(float position,
                                            double speedRpm = 10.0,
                                            double currentAmps = 10.0);

std::array<uint8_t, 7> encodeSpeedCommand(float speed,
                                          double currentAmps = 10.0);

float decodeFloatBits(uint32_t bits);

double commandSpeed(const MotorEntry &motor);

double commandPosition(const MotorEntry &motor);

double commandPositionSpeed(const MotorEntry &motor);

enum class TransportMode { UdpCan, TcpTcp, CanSocketCan };

void applyDefaultRawData(MotorEntry &motor);

QByteArray buildMotorPacketBytes(const MotorEntry &motor,
                                 const QString &commandName, double param1,
                                 double param2, double param3, double param4);

QString packetToText(const QByteArray &bytes);

QString feedbackFrameToText(const MotorPackMsg &packet);

class MotorControlWindow : public QMainWindow {
  Q_OBJECT

public:
  explicit MotorControlWindow(QWidget *parent = nullptr);
  Q_INVOKABLE QVariantMap qmlState() const;
  Q_INVOKABLE void qmlSetValue(const QString &key, const QVariant &value);
  Q_INVOKABLE void qmlAction(const QString &action);

private slots:
  void onSendClicked();
  void onStopSendingClicked();
  void onSelectAllClicked();
  void onClearAllClicked();
  void onSetDirectionClicked();
  void onSetSpeedClicked();
  void onArrowUpClicked();
  void onArrowDownClicked();
  void onArrowLeftClicked();
  void onArrowRightClicked();
  void onCalibrationClicked();
  void onCalibrationTimeout();
  void sendCalibrationQueries(const QByteArray &payload,
                              const std::array<MotorPackMsg, 8> &queries,
                              int transport, const QHostAddress &udpHost,
                              quint16 udpPort);
  void onStopClicked();
  void onSaveFeedbackClicked();
  void onFrameRefreshTick();
  void onFeedbackRefreshTick();
  void onUdpReadyRead();
  void onTcpReadyRead();
  void onTelemetryReadyRead();
  void onCanReadyRead();

private:
  void setTelemetryReceiveStatus(const QString &text, bool connected);
  void startTelemetryReceive();
  void stopTelemetryReceive();
  void processTelemetryDatagram(const QByteArray &payload,
                                const QHostAddress &sender, quint16 senderPort);
  void updateTelemetryChart();
  void appendTelemetryLog(const QJsonDocument &document,
                          const QDateTime &arrivalTime);
  void initializeMotors();
  void refreshHexByteEditorsForRow(int row);
  void buildMotorControlMatrix();
  static void populateJsonInterfaces(QComboBox *combo);
  static void populateMulticastInterfaces(QComboBox *combo);
  void buildUi();
  void updateFramePreview();
  QJsonDocument buildJsonCommand() const;
  QJsonDocument buildJsonTelemetry() const;
  static bool freshFeedback(const MotorFeedbackState &state,
                            const QDateTime &now);
  void updateOdometry();
  static bool prepareJsonSocket(QUdpSocket *socket,
                                const QComboBox *interfaceCombo);
  void startJsonBroadcast();
  void stopJsonBroadcast();
  void sendJsonDatagram();
  void startTelemetryBroadcast();
  void stopTelemetryBroadcast();
  void sendTelemetryDatagram();
  void updateFeedbackTable();
  void processPackedFrames(const char *bytes, int size,
                           bool keepRemainder = false);
  void updateFeedbackFromPacket(const MotorPackMsg &packet);
  void publishFeedback(const MotorFeedbackState &state, int row);
  int feedbackDelayMs() const;
  QDoubleSpinBox *calibrationEditor(int motorId) const;
  bool processCalibrationResponse(const MotorPackMsg &packet);
  void finishCalibration(bool success, const QString &message);
  void refreshLocalAddressInfo();
  void setConnectionStatus(bool connected, const QString &text);
  bool sendCanFrame(const MotorPackMsg &packet, int &sentCount);
  void sendCurrentFrame();
  void dispatchMotorFrame(const QByteArray &payload, const QList<int> &rows,
                          int transport, const QHostAddress &udpHost,
                          quint16 udpPort, const QHostAddress &tcpHost,
                          quint16 tcpPort, const QString &tcpSourceIp);
  void setNetworkStatus(bool connected, const QString &text);
  void applyMotorRowVisualState(int row, const QString &state);
  int currentSendIntervalMs() const;
  bool prepareMotorUdp();
  bool connectMotorTcp();
  bool connectMotorTcp(const QHostAddress &target, quint16 port,
                       const QString &sourceIp);
  bool probeNetwork();
  bool ensureCanSocketOpen();
  void closeCanSocket();
  bool applySocketCanBitrate();
  void onCanBitrateSetClicked();
  void onNetworkToggleClicked();
  void onSendRateChanged(int value);
  void onSendRateSetClicked();
  void onAutoSendTick();
  void onNetworkCheck();

private:
  QList<MotorEntry> motorList_;
  std::array<MotorFeedbackState, 8> feedbackStates_{};
  QComboBox *transportCombo_ = nullptr;
  QComboBox *motorInterfaceCombo_ = nullptr;
  QLineEdit *hostEdit_ = nullptr;
  QSpinBox *portEdit_ = nullptr;
  QLineEdit *tcpHostEdit_ = nullptr;
  QSpinBox *tcpPortEdit_ = nullptr;
  QComboBox *tcpInterfaceCombo_ = nullptr;
  QLineEdit *canInterfaceEdit_ = nullptr;
  QLineEdit *canBitrateEdit_ = nullptr;
  QPushButton *canBitrateSetButton_ = nullptr;
  QDoubleSpinBox *positionCan8Edit_ = nullptr;
  QDoubleSpinBox *positionCan2Edit_ = nullptr;
  QDoubleSpinBox *positionCan6Edit_ = nullptr;
  QDoubleSpinBox *positionCan4Edit_ = nullptr;
  QDoubleSpinBox *positionSpeedEdit_ = nullptr;
  QDoubleSpinBox *positionCurrentEdit_ = nullptr;
  QDoubleSpinBox *speedCan7Edit_ = nullptr;
  QDoubleSpinBox *speedCan1Edit_ = nullptr;
  QDoubleSpinBox *speedCan5Edit_ = nullptr;
  QDoubleSpinBox *speedCan3Edit_ = nullptr;
  QDoubleSpinBox *speedCurrentEdit_ = nullptr;
  QTableWidget *motorMatrix_ = nullptr;
  QPushButton *sendButton_ = nullptr;
  QPushButton *saveButton_ = nullptr;
  QPushButton *connectButton_ = nullptr;
  QTextEdit *frameText_ = nullptr;
  QLineEdit *telemetryReceiveHostEdit_ = nullptr;
  QSpinBox *telemetryReceivePortEdit_ = nullptr;
  QComboBox *telemetryReceiveInterfaceCombo_ = nullptr;
  QPushButton *telemetryReceiveButton_ = nullptr;
  QPushButton *telemetrySaveButton_ = nullptr;
  QLabel *telemetryReceiveStatusLabel_ = nullptr;
  QLabel *telemetryLogStatusLabel_ = nullptr;
  QComboBox *telemetryChartSeriesCombo_ = nullptr;
  TelemetryChartWidget *telemetryChart_ = nullptr;
  QTableWidget *telemetryReceiveTable_ = nullptr;
  QLineEdit *jsonHostEdit_ = nullptr;
  QSpinBox *jsonPortEdit_ = nullptr;
  QDoubleSpinBox *jsonDurationEdit_ = nullptr;
  QComboBox *jsonRateEdit_ = nullptr;
  QComboBox *jsonInterfaceEdit_ = nullptr;
  QPushButton *jsonSendButton_ = nullptr;
  QLineEdit *telemetryHostEdit_ = nullptr;
  QSpinBox *telemetryPortEdit_ = nullptr;
  QComboBox *telemetryRateEdit_ = nullptr;
  QComboBox *telemetryInterfaceEdit_ = nullptr;
  QPushButton *telemetrySendButton_ = nullptr;
  QTableWidget *feedbackTable_ = nullptr;
  QWidget *rightPanel_ = nullptr;
  QLabel *localIpLabel_ = nullptr;
  QLabel *connectionStatusLabel_ = nullptr;
  QLabel *sendRateLabel_ = nullptr;
  QLabel *networkStatusLabel_ = nullptr;
  QSpinBox *sendRateEdit_ = nullptr;
  QDoubleSpinBox *initialBearingEdit_ = nullptr;
  std::array<QDoubleSpinBox *, 3> delayEdits_{};
  QPushButton *sendRateSetButton_ = nullptr;
  QTimer *frameTimer_ = nullptr;
  QTimer *feedbackTimer_ = nullptr;
  QTimer *autoSendTimer_ = nullptr;
  QTimer *networkCheckTimer_ = nullptr;
  QTimer *calibrationTimer_ = nullptr;
  QTimer *jsonTimer_ = nullptr;
  QTimer *jsonDeadlineTimer_ = nullptr;
  QTimer *jsonBlinkTimer_ = nullptr;
  QTimer *telemetryTimer_ = nullptr;
  QTimer *telemetryBlinkTimer_ = nullptr;
  QUdpSocket *udpSocket_ = nullptr;
  QUdpSocket *jsonSocket_ = nullptr;
  QUdpSocket *telemetrySocket_ = nullptr;
  QUdpSocket *telemetryReceiveSocket_ = nullptr;
  QTcpSocket *tcpSocket_ = nullptr;
  QSocketNotifier *canReadNotifier_ = nullptr;
  QToolButton *calibrationButton_ = nullptr;
  QByteArray tcpReceiveBuffer_;
  QString udpSourceIp_;
  QString tcpSourceIp_;
  std::array<bool, 8> calibrationPending_{};
  std::array<MotorFeedbackState, 8> rawFeedbackStates_{};
  int canSocket_ = -1;
  bool networkConnected_ = false;
  bool calibrationActive_ = false;
  bool calibrationResumeAutoSend_ = false;
  bool jsonBlinkOn_ = false;
  bool telemetryBlinkOn_ = false;
  quint64 telemetryGeneration_ = 0;
  QElapsedTimer jsonElapsed_;
  QElapsedTimer odometryClock_;
  double odometryX_ = 0.0;
  double odometryY_ = 0.0;
  double odometryHeading_ = 0.0;
  double odometryDistance_ = 0.0;
  bool odometryReady_ = false;
  bool odometryEnabled_ = false;
  QHostAddress jsonAddress_;
  quint16 jsonDestinationPort_ = 0;
  QHostAddress telemetryAddress_;
  quint16 telemetryDestinationPort_ = 0;
  QHostAddress telemetryReceiveGroup_;
  int telemetryReceiveInterfaceIndex_ = 0;
  QHash<QString, int> telemetryRowById_;
  QHash<QString, QString> telemetryNameById_;
  QHash<QString, QString> telemetryMeasureById_;
  QHash<QString, QVector<TelemetryChartSample>> telemetryHistory_;
  QString telemetryLogFolder_;
  QString telemetryLogFilePath_;
  QDateTime telemetryLogFileStarted_;
};

} // namespace encos
