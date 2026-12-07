#pragma once
#include <QApplication>
#include <QElapsedTimer>
#include <QFile>
#include <QHash>
#include <QMetaEnum>
#include <QTextStream>
#include <QThread>
#include <algorithm>

// Measurement switch (owner 2026-12-07: dragging an image stays jerky with GPU, snapping and all output off; the
// editor drew 8 ms per picture but showed only 14-26 pictures a second). With LIGHTING_EVENT_PROFILE=<file> set, the
// main thread's event deliveries are timed and once a second the busiest ones are appended to <file>. Without the
// variable notify() only checks one bool.
class ProfilingApplication : public QApplication {
public:
    ProfilingApplication(int& argc, char** argv) : QApplication(argc, argv)
    {
        const auto path = qEnvironmentVariable("LIGHTING_EVENT_PROFILE");
        if (path.isEmpty()) return;
        file_.setFileName(path);
        enabled_ = file_.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text);
        if (!enabled_) qWarning().noquote() << "LIGHTING_EVENT_PROFILE: cannot write" << path;
        started_.start(); window_.start();
    }

    bool notify(QObject* receiver, QEvent* event) override
    {
        if (!enabled_ || QThread::currentThread() != thread()) return QApplication::notify(receiver, event);
        // Named before delivery: the receiver or the event may be deleted while it is handled.
        const auto type = QMetaEnum::fromType<QEvent::Type>().valueToKey(event->type());
        const auto key = QString("%1 %2 %3").arg(type ? QString(type) : QString::number(event->type()),
            receiver->metaObject()->className(), receiver->objectName());
        const bool top = depth_ == 0, move = event->type() == QEvent::MouseMove;
        QElapsedTimer clock; clock.start(); ++depth_;
        const bool result = QApplication::notify(receiver, event);
        --depth_;
        auto& entry = (top ? outer_ : nested_)[key]; entry.nanoseconds += clock.nsecsElapsed(); ++entry.count;
        if (top) { busy_ += clock.nsecsElapsed(); if (move) ++moves_; if (window_.elapsed() >= 1000) flush(); }
        return result;
    }

private:
    struct Entry { qint64 nanoseconds = 0; int count = 0; };
    void flush()
    {
        QTextStream out(&file_);
        const double wall = window_.nsecsElapsed() / 1e6;
        out << QString("=== %1 s: wall %2 ms, busy in events %3 ms, top-level mouse moves %4\n")
                   .arg(started_.elapsed() / 1000.0, 0, 'f', 1).arg(wall, 0, 'f', 0).arg(busy_ / 1e6, 0, 'f', 1).arg(moves_);
        // Top level adds up to "busy"; nested deliveries happen inside them and overlap each other.
        for (auto* table : {&outer_, &nested_}) {
            QVector<QPair<QString, Entry>> sorted;
            for (auto it = table->cbegin(); it != table->cend(); ++it) sorted.append({it.key(), it.value()});
            std::sort(sorted.begin(), sorted.end(), [](const auto& a, const auto& b) { return a.second.nanoseconds > b.second.nanoseconds; });
            out << (table == &outer_ ? "  top level:\n" : "  nested:\n");
            for (int i = 0; i < std::min<qsizetype>(sorted.size(), 12); ++i)
                out << QString("    %1 ms %2x  %3\n").arg(sorted[i].second.nanoseconds / 1e6, 8, 'f', 2).arg(sorted[i].second.count, 5).arg(sorted[i].first);
            table->clear();
        }
        out.flush(); file_.flush();
        busy_ = 0; moves_ = 0; window_.restart();
    }

    bool enabled_ = false;
    QFile file_;
    QElapsedTimer started_, window_;
    QHash<QString, Entry> outer_, nested_;
    qint64 busy_ = 0;
    int depth_ = 0, moves_ = 0;
};
