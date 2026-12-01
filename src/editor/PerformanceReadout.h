#pragma once
#include <QElapsedTimer>
#include <QLabel>
#include <QTimer>
#include <functional>

// Small status bar text with what the preview costs (owner request 2026-12-01). Once a second and never on the canvas, so
// it does not cause the repaints it measures. Counts pictures that were drawn, not timer ticks; CPU 100 % is one core.
class PerformanceReadout : public QLabel {
public:
    struct Totals { qint64 frames=0, nanoseconds=0; QString path; };
    explicit PerformanceReadout(std::function<Totals()> totals, QWidget* parent = nullptr);
    void setRunning(bool running);
    static QString format(double fps, double milliseconds, double cpuPercent, const QString& path);
private:
    void sample();
    std::function<Totals()> totals_;
    QTimer timer_;
    QElapsedTimer clock_;
    Totals last_;
    double lastCpu_=0;
};
