#!/usr/bin/env bash
# Runs the DiffuScore app on a virtual display, to look at it and click in it without a desktop.
set -euo pipefail

state=${DIFFUSCORE_GUI_STATE:-/tmp/diffuscore-gui}
app=${DIFFUSCORE_BUILD:-/tmp/diffuscore-debug}/src/app/DiffuScore_artefacts/Debug/DiffuScore
screen=1280x800x24
timeout=30 # seconds, for every wait

usage()
{
    cat <<END
Usage: scripts/gui.sh <command>

  sample [name]             generate a small Project (a 6 s Source and five Signs; name: "Sample")
                            and print its folder
  start [project]           start a virtual display and the app on it, with new settings; opens
                            the Project (its folder or .diffuscore file) if given
  open <project>            open a Project in a fresh app run, keeping the display and settings
  windows                   list the visible windows: position, size and title
  shot <name>               save a screenshot of the display and print its path
  click <title> <x> <y> [button]
                            click at x, y from the top left of the window with this title, or the
                            only one whose title contains it (button: 1 left, the default; 3 right).
                            Titles are listed without the dash before "DiffuScore"
  stop                      stop the app and the display, keeping the samples and screenshots

Example:
  scripts/gui.sh start "\$(scripts/gui.sh sample)"
  scripts/gui.sh shot loaded
  scripts/gui.sh click DiffuScore 300 200
  scripts/gui.sh stop

start prints the DISPLAY, for other xdotool commands (keys, drags). Without a sound card the app
warns that it can't play the Source: the window is listed, and Return or a click on OK closes it.

Everything is kept in $state. Environment:
  DIFFUSCORE_GUI_STATE      another folder, to run a second app at the same time
  DIFFUSCORE_BUILD          the Debug build to run (default: /tmp/diffuscore-debug)
END
}

die()
{
    echo "gui.sh: $*" >&2
    exit 1
}

# wait_until <what> <command...>: retries the command until it succeeds; fails after the timeout.
wait_until()
{
    local what=$1 deadline=$((SECONDS + timeout))
    shift

    until "$@"; do
        ((SECONDS < deadline)) || { echo "gui.sh: timed out waiting for $what" >&2; return 1; }
        sleep 0.1
    done
}

# --- Processes: each is saved as "<pid> <start time>", so a PID reused by another process is never stopped.

start_time()
{
    local stat
    { stat=$(<"/proc/$1/stat"); } 2>/dev/null || return 1
    stat=${stat##*) } # after the command name, which may hold spaces
    set -- $stat
    [[ $1 != Z ]] && echo "${20}"
}

save_process() { echo "$2 $(start_time "$2")" >"$state/$1.pid"; }

is_running()
{
    local pid started
    [[ -f $state/$1.pid ]] && read -r pid started <"$state/$1.pid" && [[ -n $started && $(start_time "$pid") == "$started" ]]
}

is_stopped() { ! is_running "$1"; }

stop_process()
{
    if is_running "$1"; then
        local pid
        read -r pid _ <"$state/$1.pid"
        kill "$pid" 2>/dev/null || true
        timeout=5 wait_until "$1 to stop" is_stopped "$1" || kill -KILL "$pid" 2>/dev/null || true
        wait_until "$1 to be killed" is_stopped "$1"
    fi

    rm -f "$state/$1.pid"
}

# --- The display

has_display_number() { [[ -s $state/display ]] || is_stopped xvfb; }

start_display()
{
    rm -f "$state/display"
    setsid Xvfb -displayfd 3 -screen 0 "$screen" -nolisten tcp 3>"$state/display" </dev/null >"$state/xvfb.log" 2>&1 &
    save_process xvfb $!
    wait_until "the display" has_display_number
    is_running xvfb || die "Xvfb did not start: $(tail -n 5 "$state/xvfb.log")"
}

use_display()
{
    is_running xvfb || die "not running: use start first"
    DISPLAY=:$(<"$state/display")
    export DISPLAY
}

# The visible windows with a title, one "<id> <x>,<y> <width>x<height> <title>" a line.
windows()
{
    local id title X Y WIDTH HEIGHT

    # A window may close between two of these commands: it is left out.
    for id in $(xdotool search --onlyvisible --name . 2>/dev/null); do
        X=
        title=$(xdotool getwindowname "$id" 2>/dev/null) || continue
        eval "$(xdotool getwindowgeometry --shell "$id" 2>/dev/null | grep -E '^(X|Y|WIDTH|HEIGHT)=-?[0-9]+$')"
        [[ -z $X ]] || echo "$id $X,$Y ${WIDTH}x$HEIGHT $title"
    done
}

list_windows() { windows | cut -d ' ' -f 2-; }

picture() { import -silent -window root rgb:- | sha256sum; }

# Waits until the display has not changed for a moment.
settle()
{
    local last='' now same=0 deadline=$((SECONDS + $1))

    while ((same < 3)); do
        ((SECONDS < deadline)) || return 1
        now=$(picture)
        if [[ $now == "$last" ]]; then same=$((same + 1)); else same=0; fi
        last=$now
        sleep 0.15
    done
}

# --- The app

has_main_window() { is_stopped app || [[ $(windows) == *DiffuScore* ]]; }
has_loaded() { is_stopped app || ! list_windows | grep -qE '^[^ ]+ [^ ]+ Opening '; }

start_app()
{
    use_display
    # Without the user's XDG folders, everything the app reads or writes for its user is under HOME.
    env -u XDG_CONFIG_HOME -u XDG_DATA_HOME -u XDG_CACHE_HOME HOME="$state/home" \
        setsid "$app" "$@" </dev/null >"$state/app.log" 2>&1 &
    save_process app $!
    wait_until "the main window" has_main_window
    settle 5 || true
    wait_until "the Source to load" has_loaded
    settle "$timeout" || echo "gui.sh: the display is still changing" >&2
    is_running app || die "the app has quit: $(tail -n 5 "$state/app.log")"

    echo "DISPLAY=$DISPLAY"
    echo "App log: $state/app.log"
    list_windows
}

check_app() { [[ -x $app ]] || die "no app at $app: build it first"; }

start()
{
    check_app
    ! is_running app || die "already running: use open <project>, or stop first"
    stop_process xvfb
    rm -rf "$state/home"
    mkdir -p "$state/home"
    start_display
    start_app "$@"
}

open()
{
    check_app
    is_running xvfb || { start "$@"; return; }
    stop_process app
    start_app "$@"
}

shot()
{
    [[ $1 != */* ]] || die "a screenshot's name can't hold a /"
    use_display
    settle 3 || true # while playing, it never does
    mkdir -p "$state/shots"
    import -silent -window root "png:$state/shots/$1.png"
    echo "$state/shots/$1.png"
}

click()
{
    local title=$1 x=$2 y=$3 button=${4:-1} all line name exact=() partial=() position size
    [[ $x =~ ^[0-9]+$ && $y =~ ^[0-9]+$ && $button =~ ^[1-9]$ ]] || die "x, y and the button must be whole numbers"
    use_display
    all=$(windows)

    while read -r line; do
        name=${line#* * * }
        if [[ $name == "$title" ]]; then exact+=("$line"); fi
        if [[ $name == *"$title"* ]]; then partial+=("$line"); fi
    done <<<"$all"

    ((${#exact[@]} == 0)) || partial=("${exact[@]}")
    ((${#partial[@]} == 1)) || die "${#partial[@]} windows match \"$title\". Visible windows:"$'\n'"$(cut -d ' ' -f 2- <<<"$all")"

    read -r _ position size _ <<<"${partial[0]}"
    ((x < ${size%x*} && y < ${size#*x})) || die "$x,$y is outside the window, which is $size"
    xdotool mousemove --sync $((${position%,*} + x)) $((${position#*,} + y)) click "$button"
}

sample()
{
    local name=${1:-Sample}
    [[ -n $name && $name != */* && $name != . && $name != .. ]] || die "not a name for a Project: \"$name\""
    local folder=$state/projects/$name
    rm -rf "$folder"
    mkdir -p "$folder/Sources"

    # Stereo, 6 s: a rising tone on L, and a pulsing one on R.
    python3 - "$folder/Sources/tones.wav" <<'END'
import array, math, sys, wave

rate, seconds = 44100, 6
samples = array.array("h")
for i in range(rate * seconds):
    t = i / rate
    samples.append(int(20000 * t / seconds * math.sin(2 * math.pi * (200 + 300 * t) * t)))
    samples.append(int(16000 * (1 - t % 1) * math.sin(2 * math.pi * 1000 * t)))
if sys.byteorder == "big":
    samples.byteswap()
with wave.open(sys.argv[1], "wb") as file:
    file.setnchannels(2)
    file.setsampwidth(2)
    file.setframerate(rate)
    file.writeframes(samples.tobytes())
END

    # The format projectToXml() writes (src/core/Project.cpp). Without a <Layout>, the Score has the factory one:
    # the Waveform Lane (0) above the Spectrogram Lane (1).
    cat >"$folder/$name.diffuscore" <<'END'
<?xml version="1.0" encoding="UTF-8"?>

<DiffuScoreProject formatVersion="4">
  <Sources>
    <Source path="Sources/tones.wav" channels="2" sampleRate="44100.0" lengthInFrames="264600"/>
  </Sources>
  <Scores>
    <Score name="tones" source="Sources/tones.wav">
      <Signs>
        <TextSign lane="0" start="0.5" heightShare="0.15" colour="ffffffff" sizePercent="12">Front</TextSign>
        <TextSign lane="0" start="3.0" end="5.0" heightShare="0.8" colour="ffffd040" sizePercent="12">Rear</TextSign>
        <ShapeSign lane="0" start="1.5" end="2.8" heightShare="0.3" colour="ff40ff80" form="arrow" strokePercent="2" slopePercent="15" arrowhead="end"/>
        <ShapeSign lane="1" start="1.0" end="2.5" heightShare="0.3" colour="ffff6060" form="rectangle" strokePercent="2" heightPercent="30"/>
        <ShapeSign lane="1" start="3.5" end="5.0" heightShare="0.4" colour="ff60c0ff" form="ellipse" strokePercent="2" heightPercent="30"/>
      </Signs>
    </Score>
  </Scores>
</DiffuScoreProject>
END
    echo "$folder"
}

command=${1:-}
[[ $# -eq 0 ]] || shift

wrong_arguments()
{
    usage >&2
    exit 2
}

mkdir -p "$state"

case $command:$# in
    sample:[01] | start:[01] | open:1 | shot:1 | click:[34]) "$command" "$@" ;;
    windows:0) use_display; list_windows ;;
    stop:0) stop_process app; stop_process xvfb ;;
    help:* | -h:* | --help:*) usage ;;
    *) wrong_arguments ;;
esac
