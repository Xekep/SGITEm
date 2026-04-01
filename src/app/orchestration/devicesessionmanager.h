#ifndef APP_ORCHESTRATION_DEVICESESSIONMANAGER_H
#define APP_ORCHESTRATION_DEVICESESSIONMANAGER_H

#include <memory>
#include <vector>

#include <QString>

#include "device/protocolinfo.h"
#include "domain/fixed.h"
#include "domain/sgitem.h"

namespace protocol::model
{
class SgitemData;
}

namespace device
{
class DeviceBackend;
class IDeviceSession;
}

namespace app::orchestration
{
/// @brief Фасад над backend-слоем и набором протокольных сессий устройства.
///
/// Класс централизует владение `DeviceBackend` и `IDeviceSession`, чтобы UI-слой
/// не управлял портом, протоколами и polling-сессиями напрямую.
class DeviceSessionManager
{
public:
    DeviceSessionManager();
    ~DeviceSessionManager();

    /// @brief Создаёт backend и заданное количество сессий.
    void Initialize(int sessionCount);

    /// @brief Открывает COM-порт для всего runtime-слоя.
    bool OpenPort(const QString& portName, uint baudRate = 38400);
    void ClosePort();

    /// @brief Выполняет упорядоченное завершение backend и worker-thread.
    void Shutdown();

    device::DeviceBackend* Backend();
    const device::DeviceBackend* Backend() const;

    std::vector<std::unique_ptr<device::IDeviceSession>>* Sessions();
    const std::vector<std::unique_ptr<device::IDeviceSession>>* Sessions() const;

    int SessionCount() const;
    device::IDeviceSession& SessionAt(int index);
    const device::IDeviceSession& SessionAt(int index) const;

    bool IsPortOpen() const;
    bool IsTransportIdle() const;

    /// @brief Отправляет широковещательный сброс всем приборам на шине.
    void ResetDeviceBroadcast();

    /// @brief Открывает протоколы во всех сессиях с едиными настройками probing/fallback.
    void OpenAllProtocols(bool autoReconnect, bool legacyFallbackEnabled);
    void CloseAllProtocols();

    /// @brief Возвращает последний snapshot состояния сессии.
    domain::DeviceState StateAt(int index);
    void ConnectAt(int index, int absoluteAddr);
    void RequestDataAt(int index);
    std::unique_ptr<protocol::model::SgitemData> ResultAt(int index);
    device::DeviceCapabilities CapabilitiesAt(int index);
    bool IsDeprecatedProtocolAt(int index);
    device::WriteScope TempCorrWriteScopeAt(int index) const;
    int GasTypeAt(int index);
    QString ProtocolNameAt(int index) const;

    void DisconnectAt(int index);
    void ResetDeviceAt(int index);
    void SetTempCorrAt(int index, int8_t temp);
    void SetGasMix1At(int index, numeric::fixed value, uint orgId);
    void SetGasMix2At(int index, numeric::fixed value, uint orgId);
    void SetGasMix3At(int index, numeric::fixed value, uint orgId);
    void ResetCountersAt(int index);
    void SetPrimarySettingsAt(int index, const domain::PrimarySettings& settings);
    void ResetCalibrationAt(int index);

    /// @brief Разрывает только polling-сессии, оставляя dedicated settings-session нетронутой.
    void DisconnectPollingSessions(int dedicatedSessionIndex);

    /// @brief Разрывает все активные сессии менеджера.
    void DisconnectAll();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
} // namespace app::orchestration

#endif // APP_ORCHESTRATION_DEVICESESSIONMANAGER_H
