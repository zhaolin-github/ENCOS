#include "telemetry_chart_widget.h"

#include <QFontDatabase>
#include <QPainter>
#include <QPainterPath>
#include <QSizePolicy>

#include <QtMath>

namespace encos {

TelemetryChartWidget::TelemetryChartWidget(QWidget *parent) : QWidget(parent) {
  setMinimumHeight(200);
  setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}

void TelemetryChartWidget::setSeries(
    const QString &name, const QString &measure,
    const QVector<TelemetryChartSample> &samples, const QDateTime &now) {
  name_ = name;
  measure_ = measure;
  windowEnd_ = now;
  const QDateTime windowStart = now.addMSecs(-kWindowMs);
  samples_.clear();
  for (const TelemetryChartSample &sample : samples) {
    if (sample.arrivalTime >= windowStart && sample.arrivalTime <= now) {
      samples_.append(sample);
    }
  }
  update();
}

void TelemetryChartWidget::paintEvent(QPaintEvent *) {
  QPainter painter(this);
  painter.setRenderHint(QPainter::Antialiasing);
  painter.fillRect(rect(), QColor("#fbfcfd"));
  const QRectF plot = QRectF(rect()).adjusted(58.0, 34.0, -18.0, -34.0);
  painter.setPen(QColor("#d7dee5"));
  painter.drawRect(plot);
  painter.setPen(QColor("#52616b"));
  painter.drawText(QRectF(8.0, 6.0, width() - 16.0, 22.0),
                   Qt::AlignLeft | Qt::AlignVCenter,
                   name_.isEmpty() ? QString("Telemetry value")
                                   : QString("%1 (%2)").arg(name_, measure_));
  painter.setFont(
      QFontDatabase::systemFont(QFontDatabase::SmallestReadableFont));
  painter.drawText(QRectF(plot.left(), plot.bottom() + 6.0, plot.width(), 18.0),
                   Qt::AlignLeft | Qt::AlignVCenter,
                   windowEnd_.addMSecs(-kWindowMs).toString("hh:mm:ss.zzz"));
  painter.drawText(QRectF(plot.left(), plot.bottom() + 6.0, plot.width(), 18.0),
                   Qt::AlignRight | Qt::AlignVCenter,
                   windowEnd_.toString("hh:mm:ss.zzz"));

  if (samples_.isEmpty()) {
    painter.drawText(plot, Qt::AlignCenter,
                     "Waiting for numeric telemetry samples");
    return;
  }

  double minValue = samples_.first().value;
  double maxValue = minValue;
  for (const TelemetryChartSample &sample : samples_) {
    minValue = qMin(minValue, sample.value);
    maxValue = qMax(maxValue, sample.value);
  }
  if (qFuzzyCompare(minValue, maxValue)) {
    const double padding = qMax(1.0, qAbs(minValue) * 0.05);
    minValue -= padding;
    maxValue += padding;
  } else {
    const double padding = (maxValue - minValue) * 0.08;
    minValue -= padding;
    maxValue += padding;
  }

  for (int tick = 0; tick <= 4; ++tick) {
    const qreal y = plot.bottom() - plot.height() * tick / 4.0;
    painter.setPen(QColor("#dce3e8"));
    painter.drawLine(QPointF(plot.left(), y), QPointF(plot.right(), y));
    painter.setPen(QColor("#52616b"));
    const double tickValue = minValue + (maxValue - minValue) * tick / 4.0;
    painter.drawText(QRectF(2.0, y - 9.0, 50.0, 18.0),
                     Qt::AlignRight | Qt::AlignVCenter,
                     QString::number(tickValue, 'g', 4));
  }

  const qint64 firstMs = windowEnd_.toMSecsSinceEpoch() - kWindowMs;
  QPainterPath line;
  for (int index = 0; index < samples_.size(); ++index) {
    const TelemetryChartSample &sample = samples_[index];
    const qreal x = plot.left() +
                    plot.width() *
                        static_cast<qreal>(
                            sample.arrivalTime.toMSecsSinceEpoch() - firstMs) /
                        static_cast<qreal>(kWindowMs);
    const qreal y = plot.bottom() - plot.height() * (sample.value - minValue) /
                                        (maxValue - minValue);
    if (index == 0) {
      line.moveTo(x, y);
    } else {
      line.lineTo(x, y);
    }
  }
  painter.setPen(QPen(QColor("#087f8c"), 2.0));
  painter.drawPath(line);
  painter.setBrush(QColor("#087f8c"));
  for (const TelemetryChartSample &sample : samples_) {
    const qreal x = plot.left() +
                    plot.width() *
                        static_cast<qreal>(
                            sample.arrivalTime.toMSecsSinceEpoch() - firstMs) /
                        static_cast<qreal>(kWindowMs);
    const qreal y = plot.bottom() - plot.height() * (sample.value - minValue) /
                                        (maxValue - minValue);
    painter.drawEllipse(QPointF(x, y), 3.0, 3.0);
  }
}

} // namespace encos
