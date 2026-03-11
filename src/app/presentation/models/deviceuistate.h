#ifndef APP_UI_MODELS_DEVICEUISTATE_H
#define APP_UI_MODELS_DEVICEUISTATE_H

namespace app::ui::models
{
struct DeviceUiState
{
    bool excluded = false;
    bool noReply = false;
    bool stale = false;
    bool connected = false;
    bool deprecatedProtocol = false;
};
} // namespace app::ui::models

#endif // APP_UI_MODELS_DEVICEUISTATE_H
