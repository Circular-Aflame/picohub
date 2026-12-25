#!/system/bin/sh
# Standalone installation uses the same lock and state as PICO Studio.
umask 077
action=$1
payload=$2
base=/data/local/tmp/pico1-rest

fail() { echo "$1"; exit 1; }

tracking() {
  actual=$(dumpsys -t 2 pvrtracking | sed -n 's/^system state .*tracking mode \([13]\).*/\1/p')
  configured=$(dumpsys -t 2 ConfigurationService | tr '}' '\n' |
    sed -n 's/.*"keyName":"pxr\.trackingservice\.trackingmode","keyValue":"\([13]\)".*/\1/p')
  case "$actual:$configured" in
    3:3) echo 6DoF ;;
    1:1) echo 3DoF ;;
    *) echo unknown ;;
  esac
}

if [ ! -d "$base" ]; then
  [ "$action" = start ] || { echo absent; echo "tracking=$(tracking)"; exit 0; }
  mkdir -p "$base" || fail storage_error
fi
cd "$base" || fail storage_error

running() { [ -f lock ] && ! (flock -n 9) 9<lock; }
status() {
  if [ -f managed ] || { [ ! -f standalone ] && [ -f guard.sh ]; }; then
    echo managed
  elif [ ! -f standalone ]; then
    echo absent
  elif running; then
    cat state 2>/dev/null || echo waiting
  elif [ -f owned ]; then
    echo recover
  elif [ -f independent ]; then
    echo restart
  else
    echo stopped
  fi
  echo "tracking=$(tracking)"
}

[ "$action" != status ] || { status; exit 0; }
(
  flock -n 8 || fail busy
  [ ! -f managed ] || fail managed
  if [ ! -f standalone ] && { [ -f guard.sh ] || [ -f owned ] || [ -f independent ] || running; }; then
    fail managed
  fi

  launch() { setsid toybox nohup sh guard.sh </dev/null >/dev/null 2>&1 8>&- & }

  case "$action" in
    start)
      if running && [ -f independent ]; then status; exit 0; fi
      running && fail busy
      if [ -f owned ]; then fail recover; fi
      trap 'rm -f guard.staged' EXIT
      printf '%s' "$payload" | base64 -d >guard.staged || fail invalid_package
      sh -n guard.staged || fail invalid_package
      sh guard.staged --check || fail unsupported
      [ ! -f managed ] || fail managed
      printf 'waiting\n' >state && touch standalone && mv -f guard.staged guard.sh && touch independent || fail storage_error
      launch
      for attempt in 1 2 3 4 5; do
        if running; then status; exit 0; fi
        sleep 1
      done
      rm -f independent
      fail start_error
      ;;
    stop|remove)
      if [ ! -f standalone ]; then status; exit 0; fi
      rm -f independent || fail storage_error
      if ! running && [ -f owned ]; then
        sh guard.sh --check && launch
      fi
      for attempt in 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20; do
        running || break
        sleep 1
      done
      running && fail restore_pending
      [ ! -f managed ] || fail managed
      [ "$(tracking)" = 6DoF ] || fail recover
      rm -f owned || fail storage_error
      if [ "$action" = remove ]; then
        rm -f guard.sh state state.new transitions events.new guard.staged standalone || fail storage_error
        echo removed
        echo tracking=6DoF
      else
        status
      fi
      ;;
    *) fail invalid_action ;;
  esac
) 8>standalone.lock
