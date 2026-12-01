#pragma once

// "Launch at startup" through the per-user Windows Run registry entry. The registry is the
// source of truth, so the state shown in Settings always matches what Windows will do.
namespace AutoStart {

[[nodiscard]] bool isEnabled();
// Returns false when the entry could not be written.
bool setEnabled(bool enabled);

} // namespace AutoStart
