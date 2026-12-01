#include "PerformanceReadout.h"
#ifdef Q_OS_WIN
#include <windows.h>
#else
#include <sys/resource.h>
#endif

namespace {
double processCpuMilliseconds()
{
#ifdef Q_OS_WIN
    FILETIME created,ended,kernel,user;
    if(!GetProcessTimes(GetCurrentProcess(),&created,&ended,&kernel,&user)) return 0;
    const auto value=[](const FILETIME& time) { return (quint64(time.dwHighDateTime)<<32)|time.dwLowDateTime; };
    return (value(kernel)+value(user))/1e4;
#else
    rusage usage{};
    if(getrusage(RUSAGE_SELF,&usage)!=0) return 0;
    return (usage.ru_utime.tv_sec+usage.ru_stime.tv_sec)*1e3+(usage.ru_utime.tv_usec+usage.ru_stime.tv_usec)/1e3;
#endif
}
}

PerformanceReadout::PerformanceReadout(std::function<Totals()> totals, QWidget* parent)
    : QLabel(parent), totals_(std::move(totals))
{
    setObjectName("previewPerformance");
    setAccessibleName("Preview performance");
    setToolTip("Preview pictures per second, time to prepare and draw a picture, processor use of the editor (100 % = one core) and who draws.\n"
        "The lighting service and the LEDs are not included.");
    // Widest text reserved: the status bar must not move once a second.
    setMinimumWidth(fontMetrics().horizontalAdvance(format(188.8,888.8,1888,"GPU Direct3D 11"))+12);
    timer_.setInterval(1000);
    QObject::connect(&timer_,&QTimer::timeout,this,[this] { sample(); });
    hide();
}

void PerformanceReadout::setRunning(bool running)
{
    setVisible(running);
    if(!running) { timer_.stop(); return; }
    if(timer_.isActive()) return;
    last_=totals_(); lastCpu_=processCpuMilliseconds(); clock_.start(); clear(); timer_.start();
}

void PerformanceReadout::sample()
{
    const double elapsed=clock_.nsecsElapsed()/1e6; clock_.restart();
    const auto now=totals_(); const double cpu=processCpuMilliseconds();
    const auto frames=now.frames-last_.frames;
    setText(format(frames*1000/elapsed,frames>0 ? (now.nanoseconds-last_.nanoseconds)/1e6/frames : 0,(cpu-lastCpu_)/elapsed*100,now.path));
    last_=now; lastCpu_=cpu;
}

QString PerformanceReadout::format(double fps, double milliseconds, double cpuPercent, const QString& path)
{
    return QString("%1 fps · %2 ms · CPU %3 % · %4").arg(qRound(fps)).arg(milliseconds,0,'f',1).arg(qRound(cpuPercent)).arg(path);
}
