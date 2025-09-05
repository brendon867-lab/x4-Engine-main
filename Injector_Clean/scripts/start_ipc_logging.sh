#!/usr/bin/env bash
export X4_IPC_LOGGING=1
echo "X4_IPC_LOGGING=1 set. Launch the game from this shell to enable injector IPC logging."

LOG="$TEMP/x4_ipc_injector_*.log"
echo "Waiting for IPC log file matching: $LOG"
while ! ls $LOG 1> /dev/null 2>&1; do
  sleep 1
done

LATEST=$(ls -t $LOG | head -n1)
echo "Tailing $LATEST"
tail -n 20 -f "$LATEST"
