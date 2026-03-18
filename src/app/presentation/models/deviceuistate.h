#ifndef APP_UI_MODELS_DEVICEUISTATE_H
#define APP_UI_MODELS_DEVICEUISTATE_H

#include "app/presentation/namespacealiases.h"

namespace app::presentation::models
{
struct DeviceUiState
{
    bool excluded = false;
    bool noReply = false;
    bool stale = false;
    bool connected = false;
    bool deprecatedProtocol = false;
};
} // namespace app::presentation::models

#endif // APP_UI_MODELS_DEVICEUISTATE_H



