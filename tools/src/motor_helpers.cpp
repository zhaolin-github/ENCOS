#include "motor_control_window.h"

namespace encos {

bool isArrowKeyEditingWidget(const QWidget *focused) {
  for (const QWidget *widget = focused; widget;
       widget = widget->parentWidget()) {
    if (qobject_cast<const QAbstractSpinBox *>(widget) ||
        qobject_cast<const QLineEdit *>(widget) ||
        qobject_cast<const QComboBox *>(widget) ||
        qobject_cast<const QAbstractItemView *>(widget) ||
        qobject_cast<const QTextEdit *>(widget)) {
      return true;
    }
  }
  return false;
}

int commandDataLength(const QString &commandName) {
  if (commandName == "pos") {
    return 8;
  }
  if (commandName == "spd") {
    return 7;
  }
  if (commandName == "cur" || commandName == "tor" || commandName == "stop") {
    return 3;
  }
  if (commandName == "set-id" || commandName == "set-pos") {
    return 6;
  }
  return 8;
}

QString formatHexByte(uint8_t value) {
  return QString("%1").arg(value, 2, 16, QChar('0')).toUpper();
}

std::array<uint8_t, 8> encodePackedPosition(float position, double speedRpm,
                                            double currentAmps) {
  uint32_t positionBits = 0;
  std::memcpy(&positionBits, &position, sizeof(positionBits));

  constexpr uint64_t mode = 1;
  const uint64_t speed = static_cast<uint64_t>(std::lround(speedRpm * 10.0));
  const uint64_t current =
      static_cast<uint64_t>(std::lround(currentAmps * 10.0));
  constexpr uint64_t ack = 1;
  const uint64_t frame =
      ((mode & 0x07u) << 61) | (static_cast<uint64_t>(positionBits) << 29) |
      ((speed & 0x7FFFu) << 14) | ((current & 0x0FFFu) << 2) | (ack & 0x03u);

  std::array<uint8_t, 8> payload{};
  for (size_t i = 0; i < payload.size(); ++i) {
    payload[i] = static_cast<uint8_t>(frame >> (56 - (i * 8)));
  }
  return payload;
}

std::array<uint8_t, 7> encodeSpeedCommand(float speed, double currentAmps) {
  speed = std::round(speed * 1000.0f) / 1000.0f;
  if (std::fabs(speed) < 0.0005f) {
    speed = 0.0f;
  }

  uint32_t speedBits = 0;
  std::memcpy(&speedBits, &speed, sizeof(speedBits));
  const uint16_t current =
      static_cast<uint16_t>(std::lround(currentAmps * 10.0));
  return {{0x41, static_cast<uint8_t>(speedBits >> 24),
           static_cast<uint8_t>(speedBits >> 16),
           static_cast<uint8_t>(speedBits >> 8),
           static_cast<uint8_t>(speedBits), static_cast<uint8_t>(current >> 8),
           static_cast<uint8_t>(current)}};
}

float decodeFloatBits(uint32_t bits) {
  float value = 0.0f;
  std::memcpy(&value, &bits, sizeof(value));
  return std::isfinite(value) ? value : 0.0f;
}

double commandSpeed(const MotorEntry &motor) {
  if (motor.commandName != "spd") {
    return 0.0;
  }
  if (!motor.rawPayloadManual) {
    return motor.param1;
  }
  if (motor.rawDataLen < 5 || motor.rawData[0] != 0x41) {
    return 0.0;
  }
  const uint32_t bits = (static_cast<uint32_t>(motor.rawData[1]) << 24) |
                        (static_cast<uint32_t>(motor.rawData[2]) << 16) |
                        (static_cast<uint32_t>(motor.rawData[3]) << 8) |
                        motor.rawData[4];
  return decodeFloatBits(bits);
}

double commandPosition(const MotorEntry &motor) {
  if (motor.commandName != "pos") {
    return 0.0;
  }
  if (!motor.rawPayloadManual) {
    return motor.param1;
  }
  if (motor.rawDataLen < 8 || (motor.rawData[0] >> 5) != 1) {
    return 0.0;
  }
  uint64_t frame = 0;
  for (uint8_t byte : motor.rawData) {
    frame = (frame << 8) | byte;
  }
  return decodeFloatBits(static_cast<uint32_t>((frame >> 29) & 0xFFFFFFFFu));
}

double commandPositionSpeed(const MotorEntry &motor) {
  if (motor.commandName != "pos") {
    return 0.0;
  }
  if (!motor.rawPayloadManual) {
    return motor.param2;
  }
  if (motor.rawDataLen < 8 || (motor.rawData[0] >> 5) != 1) {
    return 0.0;
  }
  uint64_t frame = 0;
  for (uint8_t byte : motor.rawData) {
    frame = (frame << 8) | byte;
  }
  return static_cast<double>((frame >> 14) & 0x7FFFu) / 10.0;
}

void applyDefaultRawData(MotorEntry &motor) {
  std::fill(motor.rawData.begin(), motor.rawData.end(),
            static_cast<uint8_t>(0x00));
  motor.rawDataLen = commandDataLength(motor.commandName);
  motor.rawPayloadManual = false;

  if (motor.commandName == "spd") {
    const auto payload = encodeSpeedCommand(0.0f);
    std::copy(payload.begin(), payload.end(), motor.rawData.begin());
    motor.rawPayloadManual = true;
  } else if (motor.commandName == "pos") {
    motor.rawData = encodePackedPosition(0.0f);
    motor.rawPayloadManual = true;
  } else if (motor.commandName == "cur") {
    motor.rawData[0] = 0x60;
    motor.rawData[1] = 0x00;
    motor.rawData[2] = 0x00;
  } else if (motor.commandName == "tor") {
    motor.rawData[0] = 0x64;
    motor.rawData[1] = 0x00;
    motor.rawData[2] = 0x00;
  } else if (motor.commandName == "stop") {
    motor.rawData[0] = 0x00;
    motor.rawData[1] = 0x00;
    motor.rawData[2] = 0x00;
  } else if (motor.commandName == "set-pos") {
    motor.rawData[0] = 0x00;
    motor.rawData[1] = 0x00;
    motor.rawData[2] = 0x00;
    motor.rawData[3] = 0x03;
    motor.rawData[4] = 0x00;
    motor.rawData[5] = 0x00;
  } else if (motor.commandName == "set-id") {
    motor.rawData[0] = 0x00;
    motor.rawData[1] = 0x00;
    motor.rawData[2] = 0x00;
    motor.rawData[3] = 0x04;
    motor.rawData[4] = 0x00;
    motor.rawData[5] = 0x00;
  }
}

QByteArray buildMotorPacketBytes(const MotorEntry &motor,
                                 const QString &commandName, double param1,
                                 double param2, double param3, double param4) {
  MotorConfig cfg =
      motor_config_make(1, 0, static_cast<uint16_t>(motor.id), motor.model);
  MotorPackMsg packet{};

  if (motor.rawPayloadManual) {
    packet.id = static_cast<uint32_t>(motor.id);
    packet.frame_flags = 0x00;
    packet.len = static_cast<uint8_t>(motor.rawDataLen);
    std::memset(packet.data, 0, sizeof(packet.data));
    for (int i = 0; i < motor.rawDataLen; ++i) {
      packet.data[i] = motor.rawData[i];
    }
  } else if (commandName == "spd") {
    motor_build_spd_control(&cfg, static_cast<float>(param1),
                            static_cast<float>(param2), kFeedbackType1,
                            &packet);
  } else if (commandName == "pos") {
    motor_build_pos_control(
        &cfg, static_cast<float>(param1), static_cast<float>(param2),
        static_cast<float>(param3), kFeedbackType1, &packet);
  } else if (commandName == "cur") {
    motor_build_cur_control(&cfg, static_cast<float>(param1),
                            static_cast<uint8_t>(param2), &packet);
  } else if (commandName == "tor") {
    motor_build_tor_control(&cfg, static_cast<float>(param1),
                            static_cast<uint8_t>(param2), &packet);
  } else if (commandName == "stop") {
    motor_build_stop(&cfg, MOTOR_STOP_FULL_BRAKE, static_cast<float>(param1),
                     static_cast<uint8_t>(param2), &packet);
  } else if (commandName == "set-pos") {
    motor_build_set_pos(&cfg, static_cast<float>(param1), &packet);
  } else if (commandName == "set-id") {
    motor_build_set_id(&cfg, static_cast<uint16_t>(param1), &packet);
  } else {
    motor_build_spd_control(&cfg, 0.0f, 0.0f, 0, &packet);
  }

  QByteArray out;
  out.resize(static_cast<int>(sizeof(packet)));
  std::memcpy(out.data(), &packet, sizeof(packet));
  return out;
}

QString packetToText(const QByteArray &bytes) {
  QString out;
  if (bytes.size() < static_cast<int>(sizeof(MotorPackMsg))) {
    return "invalid packet";
  }

  MotorPackMsg packet{};
  std::memcpy(&packet, bytes.constData(), sizeof(packet));

  out = QString("CAN id=%1 flags=0x%2 len=%3 data=")
            .arg(packet.id)
            .arg(static_cast<int>(packet.frame_flags), 2, 16, QChar('0'))
            .arg(static_cast<int>(packet.len));

  for (uint8_t i = 0; i < packet.len; ++i) {
    out +=
        QString("%1 ").arg(static_cast<int>(packet.data[i]), 2, 16, QChar('0'));
  }
  return out;
}

QString feedbackFrameToText(const MotorPackMsg &packet) {
  QString out = QString("0x%1 [").arg(packet.id, 3, 16, QChar('0')).toUpper();
  const uint8_t length = packet.len > sizeof(packet.data)
                             ? static_cast<uint8_t>(sizeof(packet.data))
                             : packet.len;
  for (uint8_t i = 0; i < length; ++i) {
    if (i != 0) {
      out += ' ';
    }
    out += formatHexByte(packet.data[i]);
  }
  out += ']';
  return out;
}

} // namespace encos
