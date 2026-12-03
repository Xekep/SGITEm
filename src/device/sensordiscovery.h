#ifndef DEVICE_SENSORDISCOVERY_H
#define DEVICE_SENSORDISCOVERY_H

#include <functional>
#include <optional>

#include <QByteArray>
#include <QDeadlineTimer>
#include <QTimer>
#include <QVector>

namespace device
{
class Port;

class SensorDiscovery final : public QObject
{
public:
    using Completed = std::function<void(std::optional<QVector<int>>)>;

    explicit SensorDiscovery(QObject* parent = nullptr);
    void Start(Port& port, Completed completed);
    void Cancel();
    void Abort();
    bool IsActive() const { return port_ != nullptr; }
    void ReadAvailable();

private:
    void ProbeNextAddress();
    void Finish(std::optional<QVector<int>> result);

    QTimer timer_{this};
    QDeadlineTimer responseDeadline_;
    Port* port_ = nullptr;
    int address_ = 0;
    bool foundAtAddress_ = false;
    bool cancelRequested_ = false;
    QByteArray response_;
    QVector<int> foundAddresses_;
    Completed completed_;
};
}

#endif
