// shim pipe_client.cpp - forwards to ipc/pipe_client_simple implementation
#include "..\..\ipc\pipe_client_simple.cpp"

// This file intentionally includes the simple implementation to satisfy
// legacy CMake project references that expect pipe_client.cpp in this folder.
