#pragma once
#include "OutputScheduler.h"
#include "editor/LightingWindow.h"
#include <QWidget>
#include <vector>
#include <QSet>
class QTimer;
class QLabel;
struct OutputConnection {
    OutputFrame initial;
    OutputScheduler::SessionFactory factory;
    std::function<bool()> present;
};
// Connection preparation is injected; tests supply fake transports and never open hardware.
class OutputPanel : public QWidget {
    Q_OBJECT
public:
    using Authorize = std::function<QVector<OutputConnection>(QWidget*, const QVector<OutputFrame>&)>;
    OutputPanel(LightingWindow& window, Authorize authorize, QWidget* parent = nullptr);
    void stopOutput();
    void enableAutomaticOutput();
    // After Windows resumes, devices may have dropped Direct mode (JARGB2 read mode 0, see
    // docs/JARGB2_TOPOLOGY_TEST.md); fresh sessions re-arm them. No-op while output is stopped.
    void reconnectAfterResume();
    // The Devices action bar (LightingWindow::pauseRequested). Resume with no keys starts output for every channel
    // that is not paused, like the former Resume button with a whole endpoint chosen.
    void pauseChannels(const QStringList& keys);
    void resumeChannels(const QStringList& keys = {});
signals:
    void outputStateChanged(const QString& state);
private:
    void start(bool includeMissing = false, bool retryApprovedOnly = false);
    void stop(const QString& reason);
    void dispatch(const QImage& frame);
    void refresh();
    OutputFrame enabledFrame(OutputFrame frame) const;
    QSet<QString> pausedChannels_;
    bool active() const;
    struct Connection {
        OutputFrame approved;
        std::unique_ptr<OutputScheduler> scheduler;
        quint64 generation = 0;
    };
    LightingWindow& window_;
    Authorize authorize_;
    std::vector<Connection> connections_;
    bool authorizing_ = false, stopping_ = false;
    QTimer* automatic_;
    QVector<OutputFrame> configured_;
    QLabel *status_;
    QString message_ = "Waiting for configured hardware.";
};
