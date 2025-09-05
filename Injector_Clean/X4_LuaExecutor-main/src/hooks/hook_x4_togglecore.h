#pragma once

// Installs a minimal safety hook at X4.exe + 0x004C45E0 that early-outs
// when the second fastcall argument (ctx) is null. Returns true on success.
bool InstallToggleCoreNullGuard();

// Sets the game readiness flag, allowing the hook to process calls normally
void SetGameReady(bool ready);
