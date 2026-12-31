#pragma once
namespace bm::console {
// Ask the system to switch to Vita Settings. It may first ask the driver to
// close BMVita. Returns false when the request is refused.
bool openVitaSettings();
} // namespace bm::console
