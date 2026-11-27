#pragma once

#include <QDateTime>
#include <QString>
#include <QVector>
#include <QWidget>

namespace encos {

struct TelemetryChartSample {
  QDateTime arrivalTime;
  double value = 0.0;
};

class TelemetryChartWidget : public QWidget {
public:
  static constexpr qint64 kWindowMs = 30000;

  explicit TelemetryChartWidget(QWidget *parent = nullptr);

  void setSeries(const QString &name, const QString &measure,
                 const QVector<TelemetryChartSample> &samples,
                 const QDateTime &now);

protected:
  void paintEvent(QPaintEvent *) override;

private:
  QString name_;
  QString measure_;
  QVector<TelemetryChartSample> samples_;
  QDateTime windowEnd_;
};

} // namespace encos
