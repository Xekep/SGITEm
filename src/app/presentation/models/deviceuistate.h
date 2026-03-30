#ifndef APP_UI_MODELS_DEVICEUISTATE_H
#define APP_UI_MODELS_DEVICEUISTATE_H


namespace app::presentation::models
{
struct DeviceUiState
{
    bool excluded = false;
    bool noReply = false;
    int degradedSignalLevel = -1;
    bool stale = false;
    bool connected = false;
    bool deprecatedProtocol = false;
};
} // namespace app::presentation::models

#endif // APP_UI_MODELS_DEVICEUISTATE_H



