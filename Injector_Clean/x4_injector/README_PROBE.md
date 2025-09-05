Injector probe helper

What this does
- The injector DLL now contains a background probe that will try to connect to the mod/engine pipes, perform a handshake, and then continuously read messages from the commands pipe, logging received messages.

How to run
- Build the `x4_injector` project in `phase1/build` (Release).
- Load the DLL into a host process (game or test process). The DLL will automatically start the probe on `DLL_PROCESS_ATTACH`.
- Alternatively, call the exported `RunProbe` function via `rundll32`:

  rundll32.exe x4_injector.dll,RunProbe

Notes
- The probe is intentionally read-only: it performs no writes other than the initial handshake.
- It uses the same length-prefixed JSON framing and handshake implemented in `pipe_client.cpp`.
- Logs go to `OutputDebugString` and `spdlog` (console/registered sinks). Use DebugView or attach a debugger to see messages.

Next steps you can ask me to run
- Add a config to `Injector.ini` to control probe enable/disable and pipe names.
- Add more structured logging (dump full JSON) behind a verbose flag.
- Implement safe write capability guarded by config and runtime confirmation.
