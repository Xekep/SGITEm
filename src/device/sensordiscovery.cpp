#include "device/sensordiscovery.h"

#include <utility>

#include "device/port.h"
#include "domain/sensordiscovery.h"
#include "protocol/modern/crc16.h"

namespace device
{
namespace
{
using namespace domain::sensor_discovery;
constexpr int kInitialQuietMs = 80;
constexpr int kInterFrameGapMs = 2;
constexpr int kMaxResponseBytes = 255;

QByteArray BuildReadRequest(int address)
{
    // PISKm reads four holding registers starting at 0x0001.
    auto frame = QByteArray::fromHex("000300010004");
    frame[0] = static_cast<char>(address);
    const auto crc = protocol::Crc16::Calculate(frame);
    frame.append(static_cast<char>(crc >> 8));
    frame.append(static_cast<char>(crc & 0xff));
    return frame;
}

bool ContainsResponse(const QByteArray& bytes, int address)
{
    for (qsizetype offset = 0; offset <= bytes.size() - 5; ++offset)
    {
        if (static_cast<unsigned char>(bytes[offset]) != address)
            continue;
        const auto function = static_cast<unsigned char>(bytes[offset + 1]);
        const auto byteCount = static_cast<unsigned char>(bytes[offset + 2]);
        qsizetype length = 0;
        if (function == 0x83)
            length = 5;
        else if (function == 0x03 && byteCount >= 2 && byteCount <= 250 && byteCount % 2 == 0)
            length = 5 + byteCount;
        if (length != 0 && length <= bytes.size() - offset &&
            protocol::Crc16::Calculate(bytes.mid(offset, length)) == 0)
            return true;
    }
    return false;
}
}

SensorDiscovery::SensorDiscovery(QObject* parent) : QObject(parent)
{
    timer_.setSingleShot(true);
    timer_.setTimerType(Qt::PreciseTimer);
    connect(&timer_, &QTimer::timeout, this, &SensorDiscovery::ProbeNextAddress);
}

void SensorDiscovery::Start(Port& port, Completed completed)
{
    port_ = &port;
    completed_ = std::move(completed);
    address_ = kFirstAddress - 1;
    cancelRequested_ = false;
    foundAddresses_.clear();
    timer_.start(kInitialQuietMs);
}

void SensorDiscovery::Cancel()
{
    if (!IsActive())
        return;
    // Let the last request's response window end before handing the bus back.
    if (address_ >= kFirstAddress)
        cancelRequested_ = true;
    else
        Abort();
}

void SensorDiscovery::Abort()
{
    if (IsActive())
        Finish(std::nullopt);
}

void SensorDiscovery::ProbeNextAddress()
{
    if (cancelRequested_ || !port_->IsOpen())
    {
        Finish(std::nullopt);
        return;
    }
    if (address_ == kLastAddress)
    {
        Finish(std::move(foundAddresses_));
        return;
    }

    ++address_;
    (void)port_->ReadAll();
    response_.clear();
    foundAtAddress_ = false;
    responseDeadline_.setRemainingTime(kResponseWindowMs, Qt::PreciseTimer);
    const bool sent = port_->Send(BuildReadRequest(address_));
    // Send can synchronously notify the worker that the serial port closed.
    if (!IsActive())
        return;
    if (!sent)
    {
        Finish(std::nullopt);
        return;
    }
    timer_.start(kResponseWindowMs + kInterFrameGapMs);
}

void SensorDiscovery::ReadAvailable()
{
    if (!IsActive())
        return;
    const auto bytes = port_->ReadAll();
    if (address_ < kFirstAddress || foundAtAddress_ || cancelRequested_ || responseDeadline_.hasExpired())
        return;
    response_.append(bytes);
    if (ContainsResponse(response_, address_))
    {
        foundAtAddress_ = true;
        foundAddresses_.append(address_);
    }
    else if (response_.size() > kMaxResponseBytes)
    {
        response_ = response_.right(kMaxResponseBytes);
    }
}

void SensorDiscovery::Finish(std::optional<QVector<int>> result)
{
    timer_.stop();
    port_ = nullptr;
    auto completed = std::move(completed_);
    completed(std::move(result));
}
}
