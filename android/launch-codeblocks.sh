#!/data/data/com.termux/files/usr/bin/bash

# Code::Blocks launcher for Termux / Android ARM64

export DISPLAY=:1

# Start X11 and XFCE unless already running.
if ! pgrep -f 'termux-x11 :1' >/dev/null; then
    termux-x11 :1 \
        -xstartup "dbus-launch --exit-with-session xfce4-session" \
        >/dev/null 2>&1 &
    sleep 5
fi

# Bring the Termux:X11 Android application to the foreground.
am start -n com.termux.x11/.MainActivity

# Launch Code::Blocks.
exec codeblocks
