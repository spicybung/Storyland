#!/bin/sh
set -eu

launcher_directory=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
python_command=${STORYLAND_SETUP_PYTHON:-python3}

if [ -f "$launcher_directory/setup_neural_voice.py" ]; then
    exec "$python_command" -I -B "$launcher_directory/setup_neural_voice.py" --interactive "$@"
fi

setup_script="$launcher_directory/src/audio/setup_neural_voice.py"
if [ ! -f "$setup_script" ]; then
    printf '%s\n' 'ERROR: setup_neural_voice.py is missing. Extract the complete Storyland package.' >&2
    exit 1
fi

has_destination=false
for argument in "$@"; do
    case "$argument" in
        --output|--output=*|--storyland-executable|--storyland-executable=*) has_destination=true ;;
    esac
done
if [ "$has_destination" = true ]; then
    exec "$python_command" -I -B "$setup_script" --interactive "$@"
fi

for executable in "$launcher_directory/build-linux/Storyland" "$launcher_directory/build/Storyland"; do
    if [ -f "$executable" ]; then
        exec "$python_command" -I -B "$setup_script" --interactive --storyland-executable "$executable" "$@"
    fi
done
printf '%s\n' 'Pass --storyland-executable followed by the built Storyland path, or run setup_chatterbox.sh beside the packaged voice setup script.' >&2
exit 1
