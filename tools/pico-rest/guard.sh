#!/system/bin/sh
# Tested B3110 builds only. The live headset owns the session, not the PC link.
# No direct config writes. Only the official assistant changes tracking.
umask 077
supported() {
  case "$(getprop ro.product.model):$(getprop ro.build.version.incremental)" in
    B3110:20261204022939|B3110:20261217181554) return 0 ;;
    *) return 1 ;;
  esac
}
[ "$1" != --check ] || { supported; exit "$?"; }
cd /data/local/tmp/pico1-rest || exit 1
{
flock -n 9 || exit 0
supported || { echo unsupported >state; exit 1; }
mode() {
  dumpsys -t 2 pvrtracking | sed -n 's/^system state .*tracking mode \([0-9]*\).*/\1/p'
}
switch_mode() {
  case "$1" in
    on) json='{"status":"on"}' ;;
    off) json='{"status":"off"}' ;;
    *) return 1 ;;
  esac
  timeout 6 cmd app_function execute-app-function --package com.pico.assistant --function 'com.pico.assistant.base.intent.actions.SystemControlTogglePositionTrackingImpl#toggle_position_tracking' --parameters "$json" --timeout-duration 4 >/dev/null 2>&1
}
snapshot() {
  cfg=$(dumpsys -t 2 ConfigurationService | tr '}' '\n' | grep -F -e '"keyName":"pxr.3dof.freedom.calibration"' -e '"keyName":"pxr.trackingservice.trackingmode"')
  pose=$(echo "$cfg" | sed -n 's/.*"keyName":"pxr\.3dof\.freedom\.calibration","keyValue":"\([01]\)".*/\1/p')
  dof=$(echo "$cfg" | sed -n 's/.*"keyName":"pxr\.trackingservice\.trackingmode","keyValue":"\([13]\)".*/\1/p')
  power=$(dumpsys -t 2 power | grep -E 'mWakefulness=|mLastSleepTime=')
  sleepid=$(echo "$power"|sed -n 's/.*mLastSleepTime=\([0-9]*\).*/\1/p')
  echo "$power" | grep -q 'mWakefulness=Awake' && [ -n "$sleepid" ] && [ -n "$pose" ] && [ -n "$dof" ]
}
last_state=
report() {
  [ "$last_state" = "$1" ] && return 0
  echo "$1" >state.new && mv -f state.new state && last_state=$1
  (tail -n 39 transitions 2>/dev/null; echo "$(date +%s) $1") >events.new && mv -f events.new transitions
}
restore() {
  [ -f owned ] || return 0
  report restoring
  for attempt in 1 2 3; do
    if [ "$(mode)" != 3 ]; then switch_mode on; sleep 1; fi
    if [ "$(mode)" = 3 ]; then
      snapshot
      if [ "$dof" = 3 ]; then rm -f owned; report restored; return 0; fi
    fi
  done
  report recover
  return 1
}
enabled() { [ -f independent ]; }
trap 'exit 0' TERM INT
trap 'restore' EXIT
restore || exit 1
armed=0
report waiting
while enabled; do
  if ! snapshot; then
    restore || exit 1
    armed=0; report standby
  elif [ "$pose" = 0 ]; then
    restore || exit 1
    armed=1; before=$sleepid; report ready
  elif [ -f owned ]; then
    if [ "$sleepid" != "$before" ]; then restore || exit 1; armed=0
    elif [ "$dof" = 3 ] && [ "$(mode)" = 3 ]; then rm -f owned; report manual; armed=0
    elif [ "$dof" != 1 ] || [ "$(mode)" != 1 ]; then restore || exit 1; armed=0
    else report rotation; fi
  elif [ "$armed" = 1 ]; then
    armed=0
    if [ "$sleepid" = "$before" ] && [ "$dof" = 3 ] && [ "$(mode)" = 3 ] && enabled; then
      report switching
      echo 1 >owned || exit 1
      switch_mode off
      sleep 1
      if ! snapshot || [ "$pose" != 1 ] || [ "$dof" != 1 ] || [ "$(mode)" != 1 ] || [ "$sleepid" != "$before" ] || ! enabled; then
        restore || exit 1
        report failed
      else report rotation; fi
    else report manual; fi
  fi
  sleep 1
done
restore || exit 1
report stopped
} 9>lock
