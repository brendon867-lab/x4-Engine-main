# X4 AI IPC Protocol

## Overview
Injector (client) connects to engine (server) over two named pipes:
- Telemetry pipe (client->server writes): `\\.\pipe\X4AI.Telemetry`
- Commands pipe (server->client writes): `\\.\pipe\X4AI.Commands`

Server creates both pipes; client opens them.

## Framing
All messages are UTF-8 JSON.
Each message is framed with a 4-byte little-endian unsigned length prefix followed immediately by that many bytes of payload.
No trailing delimiter (no newline) is used.

Pseudo-code (write):
```
uint32_t len = (uint32_t)payload.size();
WriteFile(pipe, &len, 4, ...);
WriteFile(pipe, payload.data(), len, ...);
```
Read must first read exactly 4 bytes (loop until full) then read `len` bytes.
Reject overly large lengths (e.g. > 4MB) to avoid abuse.

## Handshake
Immediately after both pipes connect:
1. Client sends:
```
{"type":"hello","version":1,"client":"injector"}
```
2. Server validates `version` and responds:
```
{"type":"hello","version":1,"server":"engine","capabilities":["telemetry","execLua"]}
```
If version mismatch, server replies with:
```
{"type":"error","error":{"code":400,"message":"version_mismatch","server_version":1}}
```
Then closes.

## Requests / Responses
Client -> Server request (example execLua):
```
{"id":1,"method":"execLua","params":{"script":"return 1"}}
```
Server success response:
```
{"id":1,"result":{"success":true,"output":"ok"}}
```
Server error response:
```
{"id":1,"error":{"code":500,"message":"runtime_error","details":"<message>"}}
```

## Events (Optional future)
Server -> Client async event:
```
{"method":"event","params":{"type":"ai_update","data":{...}}}
```
Events have no `id`; client does not acknowledge.

## Timeouts
Recommended read timeout: 5000 ms (handshake & requests).

## Limits
- Max single message size: 1MB (configurable constant).
- Reject zero length.

## Security
- Local named pipes only; optional future token inside handshake: `"auth":"<hex>"`.

## Versioning
Increment `version` when making incompatible changes; server may support a list.
