#include "console.h"
#ifdef __vita__
#include <psp2/appmgr.h>
#endif

// Kept in its own file so the host tests can supply a recording version.
namespace bm::console {
bool openVitaSettings() {
#ifdef __vita__
    // The main page only. Other settings_dlg addresses can format a memory card.
    return sceAppMgrLaunchAppByUri(0xFFFFF, "settings_dlg:") >= 0;
#else
    return false;
#endif
}
} // namespace bm::console
