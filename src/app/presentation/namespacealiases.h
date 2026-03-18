#ifndef APP_PRESENTATION_NAMESPACEALIASES_H
#define APP_PRESENTATION_NAMESPACEALIASES_H

namespace app::presentation::controllers {}
namespace app::presentation::presenters {}
namespace app::presentation::models {}

namespace app::ui
{
namespace controllers = ::app::presentation::controllers;
namespace presenters = ::app::presentation::presenters;
namespace models = ::app::presentation::models;
} // namespace app::ui

#endif // APP_PRESENTATION_NAMESPACEALIASES_H
