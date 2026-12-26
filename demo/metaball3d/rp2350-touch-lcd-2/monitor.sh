#!/bin/bash
# The log over USB (the starter's monitor.sh): the frame rate and the time
# per frame every 5 seconds, plus what the demo prints.
# ./monitor.sh [PORT] [SECONDS]. Lines typed here go to the demo as command
# lines (see ../app/app.cpp).
exec "$(dirname "$0")/../../../starter/rp2350-touch-lcd-2/monitor.sh" "$@"
